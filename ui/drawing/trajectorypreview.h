#ifndef GALVO_TRAJECTORYPREVIEW_H
#define GALVO_TRAJECTORYPREVIEW_H

#include "control/galvoprotocol.h"

#include <QVariantAnimation>
#include <QWidget>

class TrajectoryPreview : public QWidget
{
public:
    explicit TrajectoryPreview(QWidget* parent = nullptr);
    void setPoints(const QVector<GalvoProtocol::Point>& points);
    void animateScanPath();

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void setZoom(qreal zoom);

    qreal zoom_ = 1.0;
    bool showScanPath_ = false;
    QVariantAnimation scanAnimation_;
    QVector<GalvoProtocol::Point> points_;
};

#endif // GALVO_TRAJECTORYPREVIEW_H
