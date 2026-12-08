#ifndef GALVO_TRAJECTORYPREVIEW_H
#define GALVO_TRAJECTORYPREVIEW_H

#include "control/galvoprotocol.h"

#include <QVariantAnimation>
#include <QWidget>
#include <QTimer>
#include <QSet>

class TrajectoryPreview : public QWidget
{
    Q_OBJECT
public:
    explicit TrajectoryPreview(QWidget* parent = nullptr);
    void setPoints(const QVector<GalvoProtocol::Point>& points);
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
    QVector<GalvoProtocol::Point> strokePoints(int count, int amplitude, bool closed) const;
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
    void setZoom(qreal zoom);
    void moveTarget(QPointF point);
    void dragTo(QPointF pixel);
    void appendStroke(QPointF pixel);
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
    bool showScanPath_ = false;
    QVariantAnimation scanAnimation_;
    QVector<GalvoProtocol::Point> points_;
};

#endif // GALVO_TRAJECTORYPREVIEW_H
