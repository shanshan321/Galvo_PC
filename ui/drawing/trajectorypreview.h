#ifndef GALVO_TRAJECTORYPREVIEW_H
#define GALVO_TRAJECTORYPREVIEW_H

#include "control/handdrawtrajectory.h"

#include <QVariantAnimation>
#include <QWidget>
#include <QTimer>
#include <QSet>

class TrajectoryPreview : public QWidget
{
    Q_OBJECT
public:
    explicit TrajectoryPreview(QWidget* parent = nullptr);
    void setPoints(const QVector<GalvoProtocol::Point>& points, bool closedPolyline = false);
    void animateScanPath();
    void setManualMode(bool enabled, int amplitude);
    void resetPosition();
    void setTargetPosition(quint16 x, quint16 y);
    void setHandDrawMode(bool enabled, int amplitude);
    void setKeyboardInput(bool keyboard);
    void clearStroke();
    void undoStroke();
    int strokeCount() const;
    void setGatedPoints(const QVector<GalvoProtocol::Point>& points);
    HandDrawTrajectory strokeTrajectory(int count, int amplitude, bool closed,
                                        int startHold, int endHold) const;
signals:
    void positionRequested(quint16 x, quint16 y);
    void targetChanged(quint16 x, quint16 y);
    void brightnessRequested(int delta);
    void laserToggleRequested();
    void stopRequested();
    void strokeChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void keyReleaseEvent(QKeyEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    QRectF plotRect() const;
    qreal pixelsPerUnit() const;
    QPointF viewOrigin() const;
    void setZoom(qreal zoom);
    void zoomAt(qreal zoom, QPointF anchor);
    void resetView();
    void moveTarget(QPointF point);
    void dragTo(QPointF pixel);
    void appendStroke(QPointF pixel);
    void finishStroke();
    double strokeScale() const;
    bool handDraw_ = false;
    bool drawing_ = false;
    bool keyboardInput_ = false;
    QVector<QVector<QPointF>> strokes_;
    bool gated_ = false;
    bool manual_ = false;
    bool dragging_ = false;
    int limit_ = 205;
    int wheelRemainder_ = 0;
    QPointF target_;
    QSet<int> heldKeys_;
    QTimer manualTimer_;
    bool positionPending_ = false;

    qreal zoom_ = 1.0;
    QPointF viewCenter_;
    QPointF panPosition_;
    bool panning_ = false;
    int handDrawAmplitude_ = 0;
    bool showScanPath_ = false;
    bool closedPolyline_ = false;
    QVariantAnimation scanAnimation_;
    QVector<GalvoProtocol::Point> points_;
};

#endif // GALVO_TRAJECTORYPREVIEW_H
