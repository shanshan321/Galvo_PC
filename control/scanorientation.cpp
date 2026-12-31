#include "scanorientation.h"

GalvoProtocol::Point ScanOrientation::map(GalvoProtocol::Point point) const
{
    int x = int(point.x) - GalvoProtocol::Center;
    int y = int(point.y) - GalvoProtocol::Center;
    const int turns = (quarterTurns % 4 + 4) % 4;
    for (int turn = 0; turn < turns; ++turn) {
        const int previousX = x;
        x = -y;
        y = previousX;
    }
    if (mirrorHorizontal) x = -x;
    if (mirrorVertical) y = -y;
    return {GalvoProtocol::axisCode(x), GalvoProtocol::axisCode(y), point.laserOn};
}

QVector<GalvoProtocol::Point> ScanOrientation::map(const QVector<GalvoProtocol::Point>& points) const
{
    if (!mirrorHorizontal && !mirrorVertical && quarterTurns % 4 == 0) return points;
    QVector<GalvoProtocol::Point> result;
    result.reserve(points.size());
    for (const auto point : points) result.append(map(point));
    return result;
}
