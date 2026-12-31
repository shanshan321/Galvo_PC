#ifndef GALVO_CUBETRAJECTORY_H
#define GALVO_CUBETRAJECTORY_H

#include "galvoprotocol.h"

namespace CubeTrajectory {
inline constexpr int MinRpm = 20;
inline constexpr int MaxRpm = 180;
inline constexpr int DefaultRpm = 60;

struct Loop
{
    QVector<GalvoProtocol::Point> points;
    int poseCount;
};

int poseStart(int pose, int poseCount, int pointCount);
Loop rotatingCube(int amplitudePercent, int targetFps, int rpm);
}

#endif // GALVO_CUBETRAJECTORY_H
