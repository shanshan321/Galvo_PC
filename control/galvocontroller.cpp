#include "galvocontroller.h"

#include <QSignalBlocker>

namespace {
constexpr qsizetype WriteChunkSize = 8192;
}

GalvoController::GalvoController(QObject* parent)
    : QObject(parent)
{
    writeTimeout_.setSingleShot(true);
    // Leave margin before the firmware discards a partial frame after 250 ms.
    writeTimeout_.setInterval(200);
    writeTimeout_.setTimerType(Qt::PreciseTimer);
    connect(&writeTimeout_, &QTimer::timeout, this, [this] {
        closePort(false, QStringLiteral("串口发送超时，无法确认板端输出状态"));
    });
    // The completion can close the port, so let Qt finish processing its I/O notification first.
    connect(&port_, &QSerialPort::bytesWritten, this, &GalvoController::onBytesWritten, Qt::QueuedConnection);
    connect(&port_, &QSerialPort::readyRead, this, [this] { port_.readAll(); });
    connect(&port_, &QSerialPort::errorOccurred, this, [this](QSerialPort::SerialPortError error) {
        if (error != QSerialPort::NoError && isOpen() && port_.error() == error) {
            closePort(false, QStringLiteral("串口错误：%1，无法确认板端输出状态").arg(port_.errorString()));
        }
    }, Qt::QueuedConnection);
}

bool GalvoController::isOpen() const
{
    return port_.isOpen();
}

QString GalvoController::portName() const
{
    return port_.portName();
}

bool GalvoController::isBusy() const
{
    return transfer_ != Transfer::None;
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

void GalvoController::openPort(const QString& portName, int brightnessPercent)
{
    if (isOpen() || portName.isEmpty()) {
        return;
    }

    {
        const QSignalBlocker blocker(&port_);
        port_.setPortName(portName);
        if (!port_.setBaudRate(921600) || !port_.setDataBits(QSerialPort::Data8)
            || !port_.setParity(QSerialPort::NoParity) || !port_.setStopBits(QSerialPort::OneStop)
            || !port_.setFlowControl(QSerialPort::NoFlowControl) || !port_.open(QIODevice::ReadWrite)
            || !port_.setDataTerminalReady(true)) {
            const auto error = port_.errorString();
            if (isOpen()) {
                port_.close();
            }
            emit statusChanged(QStringLiteral("无法连接 %1：%2").arg(portName, error));
            return;
        }
        // Qt queries the modem pins before setting DTR. Some CDC drivers only support setting it.
        port_.clearError();
    }

    send(Transfer::Initialize,
         GalvoProtocol::laserEnabled(false) + GalvoProtocol::center() + GalvoProtocol::brightness(brightnessPercent),
         QStringLiteral("已连接"));
}

void GalvoController::sendScan(const QVector<GalvoProtocol::Point>& points)
{
    if (isOpen() && !isBusy() && points.size() > 1) {
        const auto frame = GalvoProtocol::coordinates(points);
        if (!frame.isEmpty()) {
            send(Transfer::Scan, frame, QStringLiteral("%1 点轨迹已发送").arg(points.size()));
        }
    }
}

void GalvoController::setLaserEnabled(bool enabled)
{
    if (isOpen() && !isBusy() && enabled != laserEnabled_) {
        send(enabled ? Transfer::LaserOn : Transfer::LaserOff, GalvoProtocol::laserEnabled(enabled),
             enabled ? QStringLiteral("开光指令已发送") : QStringLiteral("关光指令已发送"));
    }
}

void GalvoController::setBrightness(int percent)
{
    if (isOpen() && !isBusy()) {
        send(Transfer::Brightness, GalvoProtocol::brightness(percent),
             QStringLiteral("亮度 %1% 指令已发送").arg(percent));
    }
}

void GalvoController::stop()
{
    if (!isOpen() || isStopping()) {
        return;
    }
    if (isBusy()) {
        // Finish the current frame before writing another header into the stream.
        stopPending_ = true;
        emit statusChanged(QStringLiteral("当前帧发送完成后关光并回中"));
        emit stateChanged();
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
    emit statusChanged(QStringLiteral("正在发送"));
    emit stateChanged();
    writeNextChunk();
}

void GalvoController::writeNextChunk()
{
    // Bound each write so a large frame can report progress before the idle timeout.
    const auto size = qMin(WriteChunkSize, frame_.size() - queuedBytes_);
    if (port_.write(frame_.constData() + queuedBytes_, size) != size) {
        closePort(false, QStringLiteral("串口写入未完成，无法确认板端输出状态"));
        return;
    }
    queuedBytes_ += size;
    chunkRemaining_ = size;
    writeTimeout_.start();
}

void GalvoController::onBytesWritten(qint64 count)
{
    if (!isBusy() || port_.error() != QSerialPort::NoError) {
        return;
    }
    chunkRemaining_ -= count;
    if (chunkRemaining_ != 0) {
        if (chunkRemaining_ > 0 && port_.bytesToWrite() > 0) {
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
    {
        const QSignalBlocker blocker(&port_);
        port_.close();
    }
    emit statusChanged(status);
    emit stateChanged();
    emit disconnected(stopSubmitted);
}

void GalvoController::sendPosition(GalvoProtocol::Point point)
{
    if (isOpen() && !isBusy() && !isDisconnecting())
        send(Transfer::Scan, GalvoProtocol::coordinates({point}), QString());
}

void GalvoController::sendGatedScan(const QVector<GalvoProtocol::Point>& points, quint8 onDelay, quint8 offDelay)
{
    if (!isOpen() || isBusy() || isDisconnecting()) return;
    const auto frame = GalvoProtocol::gatedCoordinates(points, onDelay, offDelay);
    if (!frame.isEmpty()) {
        send(Transfer::Scan, frame, QStringLiteral("%1 点逐点出光轨迹已发送").arg(points.size()));
    }
}
