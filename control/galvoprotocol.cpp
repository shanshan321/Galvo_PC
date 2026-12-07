#include "galvoprotocol.h"

#include <QtMath>

namespace {
void appendWord(QByteArray& frame, quint16 word)
{
    frame.append(static_cast<char>(word >> 8));
    frame.append(static_cast<char>(word & 0xFF));
}
}

int GalvoProtocol::pointsForFps(int fps)
{
    return qRound(double(PointsPerSecond) / qBound(1, fps, PointsPerSecond));
}

QVector<GalvoProtocol::Point> GalvoProtocol::smallCircle(int pointCount, int amplitudePercent)
{
    if (pointCount < 2 || pointCount > MaxPointsPerFrame) {
        return {};
    }

    const double radius = SmallCircleRadius * qBound(0, amplitudePercent, 100) / 100.0;
    QVector<Point> points;
    points.reserve(pointCount);
    for (int i = 0; i < pointCount; ++i) {
        const double angle = qDegreesToRadians(360.0 * i / pointCount);
        points.append(Point{static_cast<quint16>(Center + qRound(radius * qSin(angle))),
                            static_cast<quint16>(Center + qRound(radius * qCos(angle)))});
    }
    return points;
}

QByteArray GalvoProtocol::coordinates(const QVector<Point>& points)
{
    if (points.isEmpty() || points.size() > MaxPointsPerFrame) {
        return {};
    }

    QByteArray frame;
    frame.reserve(4 + 4 * points.size());
    appendWord(frame, 0xFFFF);
    appendWord(frame, static_cast<quint16>(points.size()));
    for (const Point& point : points) {
        appendWord(frame, point.x);
        appendWord(frame, point.y);
    }
    return frame;
}

QByteArray GalvoProtocol::center()
{
    return coordinates({Point{Center, Center}});
}

QByteArray GalvoProtocol::laserEnabled(bool enabled)
{
    return QByteArray::fromHex(enabled ? "FFFF00004C53A55A" : "FFFF00004C535AA5");
}

QByteArray GalvoProtocol::brightness(int percent)
{
    const int level = qRound(255.0 * qBound(0, percent, 100) / 100.0);
    auto frame = QByteArray::fromHex("FFFF00004C42");
    frame.append(static_cast<char>(level));
    frame.append(static_cast<char>(level ^ 0xFF));
    frame.append(static_cast<char>(0xA5));
    return frame;
}
