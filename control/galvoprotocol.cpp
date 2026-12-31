#include "galvoprotocol.h"

#include <QtMath>
#include <QPointF>

namespace {
void appendWord(QByteArray& frame, quint16 word)
{
    frame.append(static_cast<char>(word >> 8));
    frame.append(static_cast<char>(word & 0xFF));
}
}

quint16 GalvoProtocol::axisCode(double offset)
{
    return static_cast<quint16>(qBound(0, Center + qRound(offset), 65535));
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

    const double radius = FullScaleOffset * qBound(0, amplitudePercent, 100) / 100.0;
    QVector<Point> points;
    points.reserve(pointCount);
    for (int i = 0; i < pointCount; ++i) {
        const double angle = qDegreesToRadians(360.0 * i / pointCount);
        points.append(Point{axisCode(radius * qSin(angle)),
                            axisCode(radius * qCos(angle))});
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

QVector<GalvoProtocol::Point> GalvoProtocol::shape(int pattern, int pointCount, int amplitudePercent)
{
    if (pattern == 0) {
        return smallCircle(pointCount, amplitudePercent);
    }
    const int sides = pattern == 1 ? 4 : 3;
    if (pointCount < sides || pointCount > MaxPointsPerFrame) {
        return {};
    }
    const double radius = FullScaleOffset * qBound(0, amplitudePercent, 100) / 100.0;
    QVector<QPointF> vertices;
    if (sides == 4) {
        vertices = {{-radius, radius}, {radius, radius}, {radius, -radius}, {-radius, -radius}};
    } else {
        vertices = {{0, radius}, {radius * qSqrt(3.0) / 2, -radius / 2},
                    {-radius * qSqrt(3.0) / 2, -radius / 2}};
    }
    QVector<Point> points;
    points.reserve(pointCount);
    for (int side = 0; side < sides; ++side) {
        const int samples = pointCount / sides + (side < pointCount % sides ? 1 : 0);
        for (int i = 0; i < samples; ++i) {
            const double fraction = double(i) / samples;
            const QPointF point = vertices[side] * (1 - fraction)
                                + vertices[(side + 1) % sides] * fraction;
            points.append({axisCode(point.x()),
                           axisCode(point.y())});
        }
    }
    return points;
}

QByteArray GalvoProtocol::gatedCoordinates(const QVector<Point>& points, quint8 onDelay, quint8 offDelay)
{
    if (points.isEmpty() || points.size() > MaxPointsPerFrame) return {};
    QByteArray frame = QByteArray::fromHex("FFFFFFFE");
    appendWord(frame, static_cast<quint16>(points.size()));
    frame.append(static_cast<char>(onDelay));
    frame.append(static_cast<char>(offDelay));
    for (const auto& point : points) {
        appendWord(frame, point.x);
        appendWord(frame, point.y);
        frame.append(point.laserOn ? char(1) : char(0));
    }
    appendWord(frame, checksum(QByteArrayView(frame).sliced(2)));
    return frame;
}

quint16 GalvoProtocol::checksum(QByteArrayView bytes)
{
    quint16 crc = 0xFFFF;
    for (char byte : bytes) {
        crc ^= static_cast<quint16>(static_cast<quint8>(byte)) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            crc = static_cast<quint16>((crc & 0x8000) ? (crc << 1) ^ 0x1021 : crc << 1);
        }
    }
    return crc;
}
