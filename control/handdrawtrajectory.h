#ifndef GALVO_HANDDRAWTRAJECTORY_H
#define GALVO_HANDDRAWTRAJECTORY_H

#include "galvoprotocol.h"

#include <QPointF>

struct HandDrawTrajectory
{
    QVector<GalvoProtocol::Point> points;
    int pathCount = 0;
};

HandDrawTrajectory buildHandDrawTrajectory(const QVector<QVector<QPointF>>& strokes,
                                           int pointBudget, int amplitude, bool closed,
                                           int startHold, int endHold, bool preserveVertices = false);

#endif // GALVO_HANDDRAWTRAJECTORY_H
