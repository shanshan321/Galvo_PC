#include "galvocontroller.h"

#include <QSignalBlocker>
#include <memory>

namespace {
constexpr qsizetype WriteChunkSize = 8192;
}

GalvoController::GalvoController(QObject* parent)
    : QObject(parent)
{
    replyTimer_.setSingleShot(true);
    replyTimer_.setInterval(1200);
    connect(&replyTimer_, &QTimer::timeout, this, [this] {
        const bool polling = background_;
        if (polling) commands_.removeFirst();
        else commands_.clear();
        background_ = false;
        if (settingWindow() && (!polling || confirmation_)) finishWindow("应答超时，开窗未确认");
        if (polling && (stopPending_ || !commands_.isEmpty())) {
            dispatch();
            return;
        }
        if (disconnecting_) {
            closePort(false, "设备应答超时，未确认停止");
            return;
        }
        if (stopPending_) dispatch();
        emit statusChanged("应答超时，请查询设备状态");
        emit stateChanged();
    });
    writeTimeout_.setSingleShot(true);
    // Leave margin before the firmware discards a partial frame after 250 ms.
    writeTimeout_.setInterval(200);
    writeTimeout_.setTimerType(Qt::PreciseTimer);
    connect(&writeTimeout_, &QTimer::timeout, this, [this] {
        closePort(false, QStringLiteral("串口发送超时，无法确认板端输出状态"));
    });
    poll_.setInterval(20);
    poll_.setTimerType(Qt::PreciseTimer);
    connect(&poll_,&QTimer::timeout,this,&GalvoController::pollWindow);
    ioThread_.setObjectName("Galvo CDC");
    ioThread_.start();
}

GalvoController::~GalvoController()
{
    ioThread_.quit();
    ioThread_.wait();
}

bool GalvoController::isOpen() const
{
    return opened_;
}

QString GalvoController::portName() const
{
    return name_;
}

bool GalvoController::isBusy() const
{
    if (background_) return commands_.size()>1;
    return transfer_!=Transfer::None || !commands_.isEmpty();
}

bool GalvoController::isStopping() const
{
    return stopPending_ || transfer_ == Transfer::Stop;
}

bool GalvoController::isDisconnecting() const
{
    return disconnecting_;
}

bool GalvoController::isLaserEnabled() const
{
    return isOpen() && laserEnabled_;
}

ModeProtocol::Telemetry GalvoController::telemetry() const
{
    if (inbox_ && feedback_.mode==ModeProtocol::Track) {
        QMutexLocker lock(&inbox_->mutex);
        const auto& latest = inbox_->latest;
        if (latest.received>=trackEntered_ && latest.received>telemetry_.received)
            return latest;
    }
    return telemetry_;
}

void GalvoController::openPort(const QString& portName, int brightnessPercent, int page)
{
    if (port_ || portName.isEmpty()) return;
    auto* serial = new QSerialPort;
    initialPage_ = page;
    inbox_ = std::make_shared<Inbox>();
    port_ = serial;
    name_ = portName;
    const auto session = ++session_;
    serial->moveToThread(&ioThread_);
    connect(&ioThread_,&QThread::finished,serial,&QObject::deleteLater);
    connect(serial,&QSerialPort::bytesWritten,this,[this,session](qint64 n) {
        if (session==session_) onBytesWritten(n);
    });
    auto fail = [this,session](QString error) {
        QMetaObject::invokeMethod(this,[this,session,error] {
            if (session==session_) closePort(false,QString("串口错误：%1").arg(error));
        });
    };
    connect(serial,&QSerialPort::errorOccurred,serial,[serial,fail](auto error) {
        if (error!=QSerialPort::NoError) fail(serial->errorString());
    });
    QMetaObject::invokeMethod(serial,[this,serial,session,portName,brightnessPercent,fail,inbox=inbox_] {
        {
            QSignalBlocker blocker(serial);
            serial->setPortName(portName);
            if (!serial->setBaudRate(921600) || !serial->setDataBits(QSerialPort::Data8)
                || !serial->setParity(QSerialPort::NoParity) || !serial->setStopBits(QSerialPort::OneStop)
                || !serial->setFlowControl(QSerialPort::NoFlowControl) || !serial->open(QIODevice::ReadWrite)
                || !serial->setDataTerminalReady(true)) {
                fail(serial->errorString());
                return;
            }
            serial->clearError();
        }
        QMetaObject::invokeMethod(this,[this,session,brightnessPercent] {
            if (session!=session_) return;
            opened_ = true;
            send(Transfer::Initialize,GalvoProtocol::laserEnabled(false)+GalvoProtocol::center()
                 +GalvoProtocol::brightness(brightnessPercent),"已连接");
        });
        // The refresh timer can read the newest sample even while GUI events are queued.
        connect(serial,&QSerialPort::readyRead,serial,
                [this,serial,session,inbox,receiver=ModeProtocol::Receiver{}]() mutable {
            const auto received = ModeProtocol::Clock::now();
            const auto frames = receiver.accept(serial->readAll());
            for (qsizetype i=0; i<frames.size(); ++i) {
                const auto packet = ModeProtocol::parse(frames[i],received);
                if (frames[i][4]==0) {
                    if (packet.feedback.mode!=ModeProtocol::Track || packet.sample.received==ModeProtocol::Time{})
                        continue;
                    QMutexLocker lock(&inbox->mutex);
                    inbox->latest = packet.sample;
                    if (i+1<frames.size() && frames[i+1][4]==0) continue;
                }
                QMetaObject::invokeMethod(this,[this,session,packet] {
                    if (session==session_) receive(packet);
                });
            }
        });
    });
}

void GalvoController::sendScan(const QVector<GalvoProtocol::Point>& points)
{
    if (canDraw() && isOpen() && !isBusy() && points.size() > 1) {
        const auto frame = GalvoProtocol::coordinates(points);
        if (!frame.isEmpty()) {
            send(Transfer::Scan, frame, QStringLiteral("%1 点轨迹已发送").arg(points.size()));
        }
    }
}

void GalvoController::setLaserEnabled(bool enabled)
{
    if (canDraw() && isOpen() && !isBusy() && enabled != laserEnabled_) {
        send(enabled ? Transfer::LaserOn : Transfer::LaserOff, GalvoProtocol::laserEnabled(enabled),
             enabled ? QStringLiteral("开光指令已发送") : QStringLiteral("关光指令已发送"));
    }
}

void GalvoController::setBrightness(int percent)
{
    if (canDraw() && isOpen() && !isBusy()) {
        send(Transfer::Brightness, GalvoProtocol::brightness(percent),
             QStringLiteral("亮度 %1% 指令已发送").arg(percent));
    }
}

void GalvoController::stop()
{
    if (!isOpen() || isStopping()) {
        return;
    }
    if (isBusy() || background_) {
        // Finish the current frame before writing another header into the stream.
        stopPending_ = true;
        emit statusChanged(QStringLiteral("当前帧发送完成后关光并回中"));
        emit stateChanged();
        return;
    }
    if (feedback_.mode != ModeProtocol::Draw && disconnecting_) {
        commands_.append(ModeProtocol::Request{ModeProtocol::Switch,QByteArray(1,0)});
        dispatch();
        return;
    }
    send(Transfer::Stop, GalvoProtocol::laserEnabled(false) + GalvoProtocol::center(),
         QStringLiteral("关光与回中指令已发送"));
}

void GalvoController::disconnectPort()
{
    if (isOpen() && !disconnecting_) {
        disconnecting_ = true;
        stop();
        emit stateChanged();
    }
}

void GalvoController::send(Transfer transfer, const QByteArray& data, const QString& status)
{
    transfer_ = transfer;
    transferStatus_ = status;
    frame_ = data;
    queuedBytes_ = 0;
    if (!background_) {
        emit statusChanged(QStringLiteral("正在发送"));
        emit stateChanged();
    }
    writeNextChunk();
}

void GalvoController::writeNextChunk()
{
    // Bound each write so a large frame can report progress before the idle timeout.
    const auto size = qMin(WriteChunkSize, frame_.size() - queuedBytes_);
    const auto chunk = frame_.mid(queuedBytes_,size);
    QMetaObject::invokeMethod(port_,[this,serial=port_,session=session_,chunk] {
        if (serial->write(chunk)!=chunk.size()) {
            QMetaObject::invokeMethod(this,[this,session] {
                if (session==session_) closePort(false,"串口写入未完成");
            });
        }
    });
    queuedBytes_ += size;
    chunkRemaining_ = size;
    writeTimeout_.start();
}

void GalvoController::onBytesWritten(qint64 count)
{
    if (transfer_ == Transfer::None) {
        return;
    }
    chunkRemaining_ -= count;
    if (chunkRemaining_ != 0) {
        if (chunkRemaining_ > 0) {
            writeTimeout_.start();
        } else {
            closePort(false, QStringLiteral("串口写入未完成，无法确认板端输出状态"));
        }
        return;
    }
    if (queuedBytes_ < frame_.size()) {
        writeNextChunk();
        return;
    }

    writeTimeout_.stop();
    frame_.clear();
    const auto completed = transfer_;
    transfer_ = Transfer::None;

    if (completed == Transfer::Control) {
        dispatch();
        if (!background_) emit stateChanged();
        return;
    }
    if (completed == Transfer::Initialize && !stopPending_) {
        if (initialPage_!=ModeProtocol::Aim)
            submit({{ModeProtocol::Switch,QByteArray(1,char(initialPage_))}});
        else
            submit({{ModeProtocol::Status}});
        return;
    }
    if (completed == Transfer::LaserOn) {
        laserEnabled_ = true;
    } else if (completed == Transfer::LaserOff || completed == Transfer::Stop) {
        laserEnabled_ = false;
    }
    if (completed == Transfer::Stop && disconnecting_) {
        closePort(true, QStringLiteral("关光与回中指令已发送"));
        return;
    }
    if (stopPending_) {
        stopPending_ = false;
        stop();
        return;
    }

    emit statusChanged(completed == Transfer::Initialize ? QString() : transferStatus_);
    emit stateChanged();
}

void GalvoController::closePort(bool stopSubmitted, const QString& status)
{
    writeTimeout_.stop();
    transfer_ = Transfer::None;
    frame_.clear();
    stopPending_ = false;
    disconnecting_ = false;
    laserEnabled_ = false;
    ++session_;
    opened_ = false;
    port_->deleteLater();
    port_ = nullptr;
    poll_.stop();
    background_ = false;
    finishWindow({});
    telemetry_ = {};
    window_ = {};
    replyTimer_.stop();
    commands_.clear();
    feedback_ = {};
    inbox_.reset();
    emit statusChanged(status);
    emit stateChanged();
    emit disconnected(stopSubmitted);
}

void GalvoController::sendPosition(GalvoProtocol::Point point)
{
    if (canDraw() && isOpen() && !isBusy() && !isDisconnecting())
        send(Transfer::Scan, GalvoProtocol::coordinates({point}), QString());
}

void GalvoController::sendGatedScan(const QVector<GalvoProtocol::Point>& points, quint8 onDelay, quint8 offDelay)
{
    if (!canDraw() || !isOpen() || isBusy() || isDisconnecting()) return;
    const auto frame = GalvoProtocol::gatedCoordinates(points, onDelay, offDelay);
    if (!frame.isEmpty()) {
        send(Transfer::Scan, frame, QStringLiteral("%1 点逐点出光轨迹已发送").arg(points.size()));
    }
}

bool GalvoController::submit(QList<ModeProtocol::Request> commands)
{
    if (background_ && !disconnecting_ && commands_.size()==1 && !commands.isEmpty()) {
        commands_.append(commands);
        emit stateChanged();
        return true;
    }
    if (!isOpen() || isBusy() || disconnecting_ || commands.isEmpty()) {
        emit statusChanged("设备未连接或正忙");
        return false;
    }
    commands_ = std::move(commands);
    dispatch();
    return true;
}

void GalvoController::dispatch()
{
    if (transfer_ != Transfer::None || replyTimer_.isActive()) return;
    if (stopPending_) {
        commands_.clear();
        stopPending_ = false;
        stop();
        return;
    }
    if (commands_.isEmpty()) return;
    const auto& item = commands_.first();
    replyTimer_.start();
    send(Transfer::Control,ModeProtocol::request(item.command,++sequence_,item.data),{});
}

void GalvoController::receive(const ModeProtocol::Packet& packet)
{
    const auto& frame = packet.frame;
    const auto received = packet.received;
    using namespace ModeProtocol;
    const int cmd = quint8(frame[4]);
    if (cmd && (!replyTimer_.isActive() || commands_.isEmpty()
        || cmd != commands_.first().command || quint8(frame[5]) != sequence_)) return;
    if (quint8(frame[7]) > Track) return;
    const int result = quint8(frame[6]);
    if (!result && cmd == Read && frame[20] != commands_.first().data[0]) return;
    if (!result && cmd == Window && frame[20]!=Window) return;
    const int previous = feedback_.mode;
    feedback_ = packet.feedback;
    const bool changed = previous != feedback_.mode;
    const bool permission = feedback_.mode == Draw && (feedback_.flags & 2);
    const bool laserChanged = permission != laserEnabled_;
    laserEnabled_ = permission;
    if (changed) {
        window_ = {};
        telemetry_ = {};
        finishWindow({});
        trackEntered_ = received;
        if (feedback_.mode==Track) poll_.start();
        else poll_.stop();
        nextWindowRead_ = received;
        nextCheck_ = received;
    }
    if ((cmd==0 || cmd==Status) && !result && frame[21]==1 && feedback_.mode==Track) {
        const auto& sample = packet.sample;
        // A status query can repeat an old camera frame. Only new data renews its age.
        if (cmd==0 || sample.count!=telemetry_.count || telemetry_.received==Time{})
            telemetry_ = sample;
        else if (!sample.online)
            telemetry_.online = false;
    }
    if (!cmd) {
        if (changed || laserChanged) emit stateChanged();
        return;
    }
    const bool polling = background_;
    const bool confirmed = cmd==Switch && !result && !disconnecting_
        && !commands_.first().data.isEmpty() && commands_.first().data[0]==feedback_.mode;
    background_ = false;
    replyTimer_.stop();
    commands_.removeFirst();
    if (disconnecting_ && !stopPending_ && cmd == Switch) {
        const bool idle = !result && feedback_.mode == Idle;
        closePort(idle,idle ? "设备已待机" : "待机未确认");
        return;
    }
    if (confirmed) emit modeConfirmed(feedback_.mode);
    if (result) {
        if (!polling) commands_.clear();
        const QStringList errors{"","未知命令","参数错误","模式不符","功能预留","相机串口提交失败"};
        const auto error = errors.value(result,"设备拒绝命令");
        if (cmd==Window || (polling && confirmation_)) finishWindow(error);
        emit statusChanged(error);
    } else {
        if (cmd==Window && settingWindow()) {
            confirmation_ = Confirmation{requested_,packet.window,
                                         received+std::chrono::seconds(2)};
            emit windowMessage("已提交，等待相机确认");
        } else if (cmd==Read && frame[20]==Window && feedback_.mode==Track) {
            window_ = packet.window;
            // An expired pre-command group cannot supply a reliable counter baseline.
            if (confirmation_) {
                auto& baseline = confirmation_->before;
                if (baseline.rect.isEmpty() && !window_.rect.isEmpty()) {
                    baseline.rect = window_.rect;
                    baseline.windowCount = window_.windowCount;
                }
                if (baseline.fps<0 && window_.fps>=0) {
                    baseline.fps = window_.fps;
                    baseline.commandCount = window_.commandCount;
                }
            }
            if (confirmation_ && confirmation_->matches(window_)
                && Clock::now()-received<=std::chrono::milliseconds(100))
                finishWindow("相机已确认开窗");
        } else if (cmd == Read) {
            readback_.load(frame[20],frame.mid(22,16));
            if (commands_.isEmpty()) emit parametersRead(readback_);
        }
        if (!polling && commands_.isEmpty())
            emit statusChanged(cmd==Window ? "已提交，等待相机确认" : "设备已应答");
    }
    dispatch();
    if (!polling || changed || laserChanged) emit stateChanged();
}

void GalvoController::finishWindow(const QString& message)
{
    requested_ = {};
    confirmation_.reset();
    emit windowMessage(message);
    if (!message.isEmpty()) emit statusChanged(message);
}

void GalvoController::applyWindow(QRect rect)
{
    const auto command = ModeProtocol::setWindow(rect);
    if (command.data.isEmpty() || feedback_.mode!=ModeProtocol::Track || settingWindow()) return;
    requested_ = rect;
    if (!submit({command})) finishWindow("设备正忙，尚未提交");
    else emit windowMessage("等待 ESP 应答");
}

void GalvoController::pollWindow()
{
    using namespace ModeProtocol;
    if (confirmation_ && Clock::now()>confirmation_->deadline) finishWindow("超时，开窗未确认");
    if (isBusy() || background_ || disconnecting_ || transfer_!=Transfer::None
        || feedback_.mode!=Track || !isOpen()) return;
    const auto now = Clock::now();
    const auto sample = telemetry();
    const auto last = sample.received==Time{} ? trackEntered_ : sample.received;
    if (now>=nextCheck_ && now-last>=std::chrono::milliseconds(60)) {
        nextCheck_ = now+std::chrono::milliseconds(60);
        commands_.append(Request{Status});
    } else if (now>=nextWindowRead_) {
        nextWindowRead_ = now+std::chrono::milliseconds(45);
        commands_.append(Request{Read,QByteArray(1,Window)});
    } else {
        return;
    }
    background_ = true;
    dispatch();
}
