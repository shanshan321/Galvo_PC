#ifndef GALVO_TRAJECTORYPREVIEW_H
#define GALVO_TRAJECTORYPREVIEW_H

#include <QWidget>

class TrajectoryPreview : public QWidget
{
public:
    explicit TrajectoryPreview(QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    void setZoom(qreal zoom);

    qreal zoom_ = 1.0;
};

#endif // GALVO_TRAJECTORYPREVIEW_H
