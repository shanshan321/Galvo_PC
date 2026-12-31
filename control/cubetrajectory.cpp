#include "cubetrajectory.h"

#include <QLineF>
#include <QVector3D>
#include <QtMath>

#include <array>
#include <utility>

namespace {
// The cube has eight odd-degree vertices. Traversing the four X edges twice
// pairs them up and gives this closed route, with no diagonal or blank segment.
constexpr std::array<int, 17> Route{0, 1, 3, 2, 0, 1, 5, 4, 6, 7, 3, 2, 6, 7, 5, 4, 0};
constexpr int EdgesPerPose = int(Route.size()) - 1;

QPointF project(const QVector3D& vertex)
{
    // A fixed camera angle gives the front, side and top visible depth.
    const double yaw = qDegreesToRadians(-18.0);
    const double pitch = qDegreesToRadians(16.0);
    const double x = vertex.x() * qCos(yaw) + vertex.z() * qSin(yaw);
    const double z = vertex.z() * qCos(yaw) - vertex.x() * qSin(yaw);
    return {x, vertex.y() * qCos(pitch) - z * qSin(pitch)};
}

std::array<QPointF, 8> projectedVertices(double angle)
{
    const auto axis = QVector3D(1, 1, 1).normalized();
    const float sine = float(qSin(angle));
    const float cosine = float(qCos(angle));
    std::array<QPointF, 8> vertices;
    for (int index = 0; index < int(vertices.size()); ++index) {
        const QVector3D vertex((index & 1) ? 1 : -1, (index & 2) ? 1 : -1, (index & 4) ? 1 : -1);
        // Opposite vertices lie on the rotation axis. Keep them bit-identical
        // across poses so the beam never jumps at a pose boundary.
        const auto rotated = index == 0 || index == 7 ? vertex
            : vertex * cosine + QVector3D::crossProduct(axis, vertex) * sine
                + axis * (QVector3D::dotProduct(axis, vertex) * (1 - cosine));
        vertices[index] = project(rotated);
    }
    return vertices;
}
}

int CubeTrajectory::poseStart(int pose, int poseCount, int pointCount)
{
    return pointCount * pose / poseCount;
}

CubeTrajectory::Loop CubeTrajectory::rotatingCube(int amplitudePercent, int targetFps, int rpm)
{
    const int speed = qBound(MinRpm, rpm, MaxRpm);
    // Around the body diagonal the wireframe repeats every third of a turn.
    // Prefer full turns when one fits; at low speeds loop a symmetric portion.
    constexpr int SectorsPerRevolution = 3;
    constexpr int SecondsPerMinute = 60;
    constexpr int RpmPerSector = SecondsPerMinute / SectorsPerRevolution;
    const int revolutions = speed / SecondsPerMinute;
    const int sectors = revolutions > 0 ? revolutions * SectorsPerRevolution : speed / RpmPerSector;
    const double seconds = double(sectors * RpmPerSector) / speed;
    const int pointCount = qRound(seconds * GalvoProtocol::PointsPerSecond);
    const int poseCount = qBound(1, qRound(targetFps * seconds), pointCount / EdgesPerPose);

    const double range = GalvoProtocol::FullScaleOffset * qBound(0, amplitudePercent, 100) / 100.0;
    // A cube vertex is at most sqrt(3) units from the center, in any orientation.
    const double scale = range / qSqrt(3.0);
    QVector<GalvoProtocol::Point> points;
    points.reserve(pointCount);

    for (int pose = 0; pose < poseCount; ++pose) {
        const double angle = qDegreesToRadians((360.0 / SectorsPerRevolution) * sectors * pose / poseCount);
        const auto vertices = projectedVertices(angle);
        std::array<double, EdgesPerPose + 1> lengths{};
        for (int edge = 0; edge < EdgesPerPose; ++edge) {
            lengths[edge + 1] = lengths[edge]
                + QLineF(vertices[Route[edge]], vertices[Route[edge + 1]]).length();
        }

        // Reserve a sample at every corner so interpolation never cuts across a face.
        const int spare = poseStart(pose + 1, poseCount, pointCount)
                          - poseStart(pose, poseCount, pointCount) - EdgesPerPose;
        int allocated = 0;
        for (int edge = 0; edge < EdgesPerPose; ++edge) {
            const int throughEdge = qRound(spare * lengths[edge + 1] / lengths.back());
            const int samples = 1 + throughEdge - allocated;
            allocated = throughEdge;
            const auto from = vertices[Route[edge]];
            const auto delta = vertices[Route[edge + 1]] - from;
            for (int i = 0; i < samples; ++i) {
                const auto point = from + delta * (double(i) / samples);
                points.append({GalvoProtocol::axisCode(point.x() * scale),
                               GalvoProtocol::axisCode(point.y() * scale)});
            }
        }
    }
    return {std::move(points), poseCount};
}
