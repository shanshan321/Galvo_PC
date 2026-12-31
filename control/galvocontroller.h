#ifndef GALVO_CONTROLLER_H
#define GALVO_CONTROLLER_H

#include "galvoprotocol.h"
#include "modeprotocol.h"

#include <QSerialPort>
#include <QTimer>
#include <QThread>
#include <QMutex>
#include <memory>

class GalvoController : public QObject
{
    Q_OBJECT

public:
    explicit GalvoController(QObject* parent = nullptr);

    ~GalvoController() override;
    ModeProtocol::Telemetry telemetry() const;
    ModeProtocol::WindowSnapshot windowSnapshot() const { return window_; }
    bool expired(ModeProtocol::Time now, const ModeProtocol::Telemetry& sample) const {
        const auto last = sample.received==ModeProtocol::Time{} ? trackEntered_ : sample.received;
        return feedback_.mode==ModeProtocol::Track && now-last>std::chrono::milliseconds(100);
    }
    bool settingWindow() const { return !requested_.isEmpty(); }
    void applyWindow(QRect rect);
    bool isOpen() const;
    QString portName() const;
    bool isBusy() const;
    bool isStopping() const;
    bool isDisconnecting() const;
    bool isLaserEnabled() const;

    ModeProtocol::Feedback feedback() const { return feedback_; }
    bool submit(QList<ModeProtocol::Request> commands);
    bool canDraw() const { return feedback_.mode == ModeProtocol::Draw && commands_.isEmpty(); }
    void openPort(const QString& portName, int brightnessPercent, int page = ModeProtocol::Draw);
    void sendPosition(GalvoProtocol::Point point);
    void sendGatedScan(const QVector<GalvoProtocol::Point>& points, quint8 onDelay, quint8 offDelay);
    void sendScan(const QVector<GalvoProtocol::Point>& points);
    void setLaserEnabled(bool enabled);
    void setBrightness(int percent);
    void stop();
    void disconnectPort();

signals:
    void windowMessage(const QString& text);
    void modeConfirmed(int mode);
    void parametersRead(const ModeProtocol::Parameters& values);
    void stateChanged();
    void statusChanged(const QString& status);
    void disconnected(bool stopSubmitted);

private:
    enum class Transfer { None, Initialize, Scan, LaserOn, LaserOff, Brightness, Stop, Control };

    void send(Transfer transfer, const QByteArray& data, const QString& status);
    void writeNextChunk();
    void onBytesWritten(qint64 count);
    void closePort(bool stopSubmitted, const QString& status);

    void dispatch();
    void receive(const ModeProtocol::Packet& packet);
    void finishWindow(const QString& message);
    void pollWindow();
    struct Inbox {
        QMutex mutex;
        ModeProtocol::Telemetry latest;
    };
    std::shared_ptr<Inbox> inbox_;
    int initialPage_ = ModeProtocol::Draw;
    ModeProtocol::Time nextWindowRead_{};
    ModeProtocol::Time nextCheck_{};
    ModeProtocol::Time trackEntered_{};
    ModeProtocol::Telemetry telemetry_;
    ModeProtocol::WindowSnapshot window_;
    std::optional<ModeProtocol::Confirmation> confirmation_;
    QRect requested_;
    QTimer poll_;
    bool background_ = false;
    ModeProtocol::Feedback feedback_;
    ModeProtocol::Parameters readback_;
    QList<ModeProtocol::Request> commands_;
    QTimer replyTimer_;
    quint8 sequence_ = 0;
    QThread ioThread_;
    QSerialPort* port_ = nullptr;
    QString name_;
    bool opened_ = false;
    quint64 session_ = 0;
    QTimer writeTimeout_;
    Transfer transfer_ = Transfer::None;
    QString transferStatus_;
    QByteArray frame_;
    qsizetype queuedBytes_ = 0;
    qint64 chunkRemaining_ = 0;
    bool stopPending_ = false;
    bool disconnecting_ = false;
    bool laserEnabled_ = false;
};

#endif // GALVO_CONTROLLER_H
