#ifndef GALVO_SCANORIENTATION_H
#define GALVO_SCANORIENTATION_H

#include "galvoprotocol.h"

// Output calibration, independent of the canvas and its editable coordinates.
struct ScanOrientation
{
    bool mirrorHorizontal = false;
    bool mirrorVertical = false;
    int quarterTurns = 0; // Counterclockwise, before mirrors in the output axes.

    GalvoProtocol::Point map(GalvoProtocol::Point point) const;
    QVector<GalvoProtocol::Point> map(const QVector<GalvoProtocol::Point>& points) const;
};

#endif // GALVO_SCANORIENTATION_H
