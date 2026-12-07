#ifndef GALVO_PROTOCOL_H
#define GALVO_PROTOCOL_H

#include <QByteArray>
#include <QVector>

namespace GalvoProtocol {
inline constexpr int Center = 0x8000;
inline constexpr int SmallCircleRadius = 1024;
inline constexpr int PointsPerSecond = 25000;
inline constexpr int MaxPointsPerFrame = 25000;

struct Point
{
    quint16 x;
    quint16 y;
};

int pointsForFps(int fps);
QVector<Point> shape(int pattern, int pointCount, int amplitudePercent);
QVector<Point> smallCircle(int pointCount, int amplitudePercent);
QByteArray coordinates(const QVector<Point>& points);
QByteArray center();
QByteArray laserEnabled(bool enabled);
QByteArray brightness(int percent);
}

#endif // GALVO_PROTOCOL_H

