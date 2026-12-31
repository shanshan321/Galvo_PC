#ifndef GALVO_PROTOCOL_H
#define GALVO_PROTOCOL_H

#include <QByteArray>
#include <QVector>

namespace GalvoProtocol {
inline constexpr int Center = 0x8000;
inline constexpr int FullScaleOffset = 32768;
inline constexpr int PointsPerSecond = 25000;
inline constexpr int MaxPointsPerFrame = 25000;

struct Point
{
    quint16 x;
    quint16 y;
    bool laserOn = true;
};

quint16 checksum(QByteArrayView bytes);
quint16 axisCode(double offset);
int pointsForFps(int fps);
QVector<Point> shape(int pattern, int pointCount, int amplitudePercent);
QVector<Point> smallCircle(int pointCount, int amplitudePercent);
QByteArray coordinates(const QVector<Point>& points);
QByteArray gatedCoordinates(const QVector<Point>& points, quint8 onDelay, quint8 offDelay);
QByteArray center();
QByteArray laserEnabled(bool enabled);
QByteArray brightness(int percent);
}

#endif // GALVO_PROTOCOL_H
