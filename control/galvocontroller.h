#ifndef GALVO_CONTROLLER_H
#define GALVO_CONTROLLER_H

#include "galvoprotocol.h"

#include <QSerialPort>
#include <QTimer>

class GalvoController : public QObject
{
    Q_OBJECT

public:
    explicit GalvoController(QObject* parent = nullptr);

    bool isOpen() const;
    QString portName() const;
    bool isBusy() const;
    bool isStopping() const;
    bool isDisconnecting() const;
    bool isLaserEnabled() const;

    void openPort(const QString& portName, int brightnessPercent);
    void sendPosition(GalvoProtocol::Point point);
    void sendGatedScan(const QVector<GalvoProtocol::Point>& points, quint8 onDelay, quint8 offDelay);
    void sendScan(const QVector<GalvoProtocol::Point>& points);
    void setLaserEnabled(bool enabled);
    void setBrightness(int percent);
    void stop();
    void disconnectPort();

signals:
    void stateChanged();
    void statusChanged(const QString& status);
    void disconnected(bool stopSubmitted);

private:
    enum class Transfer { None, Initialize, Scan, LaserOn, LaserOff, Brightness, Stop };

    void send(Transfer transfer, const QByteArray& data, const QString& status);
    void writeNextChunk();
    void onBytesWritten(qint64 count);
    void closePort(bool stopSubmitted, const QString& status);

    QSerialPort port_;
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
