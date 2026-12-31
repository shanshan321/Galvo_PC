#include "trajectorypreview.h"

#include "ElaPushButton.h"
#include "ElaTheme.h"
#include "ElaToolButton.h"

#include <QHBoxLayout>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QKeyEvent>
#include <QFocusEvent>
#include <QPainter>
#include <QPolygonF>
#include <QLineF>
#include <QtMath>
#include <cmath>

TrajectoryPreview::TrajectoryPreview(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(320, 260);
    setFocusPolicy(Qt::StrongFocus);
    manualTimer_.setInterval(10);
    manualTimer_.setTimerType(Qt::PreciseTimer);
    connect(&manualTimer_, &QTimer::timeout, this, [this] {
        const int dx = heldKeys_.contains(Qt::Key_Right) - heldKeys_.contains(Qt::Key_Left);
        const int dy = heldKeys_.contains(Qt::Key_Up) - heldKeys_.contains(Qt::Key_Down);
        if (dx || dy) moveTarget(target_ + QPointF(dx, dy) * qMax(1.0, limit_ / 100.0));
        if (positionPending_) {
            positionPending_ = false;
            emit positionRequested(GalvoProtocol::axisCode(target_.x()),
                                   GalvoProtocol::axisCode(target_.y()));
        }
    });
    setAccessibleName(QStringLiteral("轨迹预览"));
    connect(eTheme, &ElaTheme::themeModeChanged, this, [this] { update(); });
    scanAnimation_.setDuration(1000);
    scanAnimation_.setStartValue(0.0);
    scanAnimation_.setEndValue(1.0);
    scanAnimation_.setEasingCurve(QEasingCurve::Linear);
    connect(&scanAnimation_, &QVariantAnimation::valueChanged, this, [this] { update(); });

    auto* tools = new QHBoxLayout(this);
    tools->setContentsMargins(0, 0, 29, 62);
    tools->setSpacing(3);
    tools->addStretch();
    const auto addZoomButton = [this, tools](ElaIconType::IconName icon, const QString& name, qreal factor) {
        auto* button = new ElaToolButton(this);
        button->setElaIcon(icon);
        button->setIconSize(QSize(16, 16));
        button->setFixedSize(32, 32);
        button->setToolTip(name);
        button->setAccessibleName(name);
        connect(button, &ElaToolButton::clicked, this, [this, factor] { setZoom(zoom_ * factor); });
        tools->addWidget(button, 0, Qt::AlignBottom);
    };
    addZoomButton(ElaIconType::MagnifyingGlassMinus, QStringLiteral("缩小预览"), 0.8);
    auto* reset = new ElaPushButton(QStringLiteral("重置"), this);
    reset->setFixedSize(50, 32);
    reset->setToolTip(QStringLiteral("居中显示；手绘时适配当前扫描幅度"));
    connect(reset, &ElaPushButton::clicked, this, &TrajectoryPreview::resetView);
    tools->addWidget(reset, 0, Qt::AlignBottom);
    addZoomButton(ElaIconType::MagnifyingGlassPlus, QStringLiteral("放大预览"), 1.25);
}

QRectF TrajectoryPreview::plotRect() const
{
    return QRectF(rect()).adjusted(53, 23, -23, -56);
}

qreal TrajectoryPreview::pixelsPerUnit() const
{
    const auto plot = plotRect();
    return qMax(1.0, qMin(plot.width(), plot.height())) * 0.45 * zoom_;
}

QPointF TrajectoryPreview::viewOrigin() const
{
    return plotRect().center() - QPointF(viewCenter_.x(), -viewCenter_.y()) * pixelsPerUnit();
}

void TrajectoryPreview::setZoom(qreal zoom)
{
    if (!qIsFinite(zoom)) return;
    zoom_ = qBound(0.0001, zoom, 1000000.0);
    update();
}

void TrajectoryPreview::zoomAt(qreal zoom, QPointF anchor)
{
    if (!qIsFinite(zoom)) return;
    const QPointF offset = anchor - plotRect().center();
    const QPointF direction(offset.x(), -offset.y());
    const QPointF before = viewCenter_ + direction / pixelsPerUnit();
    setZoom(zoom);
    viewCenter_ = before - direction / pixelsPerUnit();
    update();
}

void TrajectoryPreview::resetView()
{
    viewCenter_ = {};
    setZoom(handDraw_ ? double(GalvoProtocol::FullScaleOffset) / qMax(1, limit_) : 1.0);
}

void TrajectoryPreview::setPoints(const QVector<GalvoProtocol::Point>& points, bool closedPolyline)
{
    scanAnimation_.stop();
    showScanPath_ = false;
    points_ = points;
    closedPolyline_ = closedPolyline;
    gated_ = false;
    update();
}

void TrajectoryPreview::animateScanPath()
{
    if (points_.size() < 2) {
        return;
    }
    scanAnimation_.stop();
    showScanPath_ = true;
    scanAnimation_.start();
    update();
}

void TrajectoryPreview::paintEvent(QPaintEvent*)
{
    const auto theme = eTheme->getThemeMode();
    const bool dark = theme == ElaThemeType::Dark;
    const QColor grid = dark ? ElaThemeColor(theme, BasicBase) : QColor("#DFE7EF");
    const QColor axes = dark ? ElaThemeColor(theme, BasicBorderDeep) : QColor("#869BAE");
    const QColor text = dark ? ElaThemeColor(theme, BasicTextCategory) : QColor("#465D72");
    const QColor trace(dark ? "#42D9EB" : "#00798F");
    QPainter painter(this);

    const QRectF plot = plotRect();
    const QPointF origin = viewOrigin();
    const qreal unitScale = pixelsPerUnit();
    // Keep the grid readable at both very small and very large view scales.
    const qreal desiredStep = 70.0 / unitScale;
    const qreal magnitude = qPow(10.0, qFloor(qLn(desiredStep) / qLn(10.0)));
    const qreal fraction = desiredStep / magnitude;
    const qreal tickStep = magnitude * (fraction <= 1 ? 1 : fraction <= 2 ? 2 : fraction <= 5 ? 5 : 10);
    const qreal gridSpacing = unitScale * tickStep;
    const qreal firstX = std::ceil((plot.left() - origin.x()) / gridSpacing);
    const qreal firstY = std::ceil((origin.y() - plot.bottom()) / gridSpacing);
    const int decimals = qBound(0, int(qCeil(-qLn(tickStep) / qLn(10.0))), 8);
    const auto tickLabel = [tickStep, decimals](qreal tick) {
        const double value = tick * tickStep;
        const QString label = QString::number(value, 'f', decimals);
        return label.size() <= 7 ? label : QString::number(value, 'g', 3);
    };
    QFont tickFont = font();
    tickFont.setPixelSize(12);
    painter.setFont(tickFont);

    for (int index = 0; index <= int(plot.width() / gridSpacing) + 1; ++index) {
        const qreal tick = firstX + index;
        const qreal x = origin.x() + tick * gridSpacing;
        if (x > plot.right()) break;
        painter.setPen(tick == 0 ? axes : grid);
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        painter.setPen(text);
        painter.drawText(QRectF(x - 40, plot.bottom() + 6, 80, 18), Qt::AlignCenter,
                         tickLabel(tick));
    }
    for (int index = 0; index <= int(plot.height() / gridSpacing) + 1; ++index) {
        const qreal tick = firstY + index;
        const qreal y = origin.y() - tick * gridSpacing;
        if (y < plot.top()) break;
        painter.setPen(tick == 0 ? axes : grid);
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter.setPen(text);
        painter.drawText(QRectF(3, y - 9, 44, 18), Qt::AlignRight | Qt::AlignVCenter,
                         tickLabel(tick));
    }
    painter.setPen(grid);
    painter.drawRect(plot);
    painter.setPen(text);
    painter.drawText(QRectF(plot.left(), plot.bottom() + 26, plot.width(), 18), Qt::AlignCenter,
                     QStringLiteral("X"));
    painter.drawText(QRectF(3, plot.top() - 21, 15, 18), Qt::AlignCenter, QStringLiteral("Y"));

    if (handDraw_) {
        painter.save();
        painter.setClipRect(plot);
        const qreal extent = unitScale * limit_ / GalvoProtocol::FullScaleOffset;
        painter.setPen(QPen(axes, 1, Qt::DashLine));
        painter.drawRect(QRectF(origin - QPointF(extent, extent), QSizeF(2 * extent, 2 * extent)));
        painter.restore();
    }

    if (handDraw_ && !strokes_.isEmpty() && points_.isEmpty()) {
        painter.setClipRect(plot);
        const double scale = unitScale * limit_ / GalvoProtocol::FullScaleOffset;
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(trace, 2));
        for (const auto& stroke : strokes_) {
            QPolygonF line;
            for (const QPointF& point : stroke) {
                line.append(origin + QPointF(point.x(), -point.y()) * scale);
            }
            if (line.size() == 1) painter.drawEllipse(line.first(), 3, 3);
            else painter.drawPolyline(line);
        }
        return;
    }
    if (manual_) {
        painter.setClipRect(plot);
        const QPointF marker = origin + QPointF(target_.x(), -target_.y())
                             * (unitScale / GalvoProtocol::FullScaleOffset);
        painter.setPen(QPen(trace, 2));
        painter.drawEllipse(marker, 5, 5);
        painter.drawLine(marker - QPointF(9, 0), marker + QPointF(9, 0));
        painter.drawLine(marker - QPointF(0, 9), marker + QPointF(0, 9));
        return;
    }
    if (points_.isEmpty()) {
        return;
    }

    painter.setClipRect(plot);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal pixelsPerCode = unitScale / GalvoProtocol::FullScaleOffset;
    QPolygonF plotPoints;
    plotPoints.reserve(points_.size());
    for (const auto& point : points_) {
        plotPoints.append(origin + QPointF(point.x - GalvoProtocol::Center,
                                           GalvoProtocol::Center - point.y) * pixelsPerCode);
    }

    if (gated_) {
        const qreal progress = showScanPath_
            ? scanAnimation_.currentValue().toReal() * plotPoints.size() : plotPoints.size();
        for (qsizetype i = 0; i < plotPoints.size(); ++i) {
            const bool lit = i + 1 < plotPoints.size() && points_[i].laserOn;
            const qreal fraction = qBound(0.0, progress - i, 1.0);
            if (showScanPath_ && fraction <= 0) break;
            painter.setPen(QPen(lit ? trace : axes, lit ? 2.0 : 1.0,
                                lit ? Qt::SolidLine : Qt::DashLine));
            const QPointF from = plotPoints[i];
            const QPointF to = plotPoints[(i + 1) % plotPoints.size()];
            painter.drawLine(from, from + (to - from) * fraction);
        }
        return;
    }

    if (closedPolyline_) {
        plotPoints.append(plotPoints.first());
        painter.setPen(QPen(trace, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.drawPolyline(plotPoints);
        return;
    }

    QColor pointColor = trace;
    if (showScanPath_) {
        pointColor.setAlpha(90);
    }
    painter.setPen(QPen(pointColor, 1.5, Qt::SolidLine, Qt::RoundCap));
    painter.drawPoints(plotPoints);
    if (!showScanPath_) {
        return;
    }

    // Include the return from the final point to the first in the one-second preview.
    const qreal segmentProgress = scanAnimation_.currentValue().toReal() * plotPoints.size();
    const qsizetype completedSegments = qMin(qsizetype(segmentProgress), plotPoints.size());
    QPolygonF visiblePath;
    visiblePath.reserve(completedSegments + 2);
    for (qsizetype index = 0; index <= completedSegments; ++index) {
        visiblePath.append(plotPoints[index % plotPoints.size()]);
    }
    if (completedSegments < plotPoints.size()) {
        const QPointF from = plotPoints[completedSegments];
        const QPointF to = plotPoints[(completedSegments + 1) % plotPoints.size()];
        visiblePath.append(from + (to - from) * (segmentProgress - completedSegments));
    }
    painter.setPen(QPen(trace, 2));
    painter.drawPolyline(visiblePath);
    if (scanAnimation_.state() == QAbstractAnimation::Running) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(dark ? QColor("#F5FAFF") : QColor("#233849"));
        painter.drawEllipse(visiblePath.last(), 3.5, 3.5);
    }
}

void TrajectoryPreview::setManualMode(bool enabled, int amplitude)
{
    manual_ = enabled;
    limit_ = qRound(GalvoProtocol::FullScaleOffset * amplitude / 100.0);
    heldKeys_.clear();
    dragging_ = false;
    positionPending_ = false;
    if (enabled) {
        manualTimer_.start();
        moveTarget(target_);
        setToolTip(QStringLiteral("左键拖动，右键/空格开关激光，滚轮/+/-调亮度，方向键移动，Esc关光回中"));
    } else {
        manualTimer_.stop();
        setToolTip(QString());
    }
    update();
}
void TrajectoryPreview::resetPosition()
{
    heldKeys_.clear();
    dragging_ = false;
    target_ = {};
    emit targetChanged(GalvoProtocol::Center, GalvoProtocol::Center);
    positionPending_ = false;
    update();
}
void TrajectoryPreview::moveTarget(QPointF point)
{
    target_ = {qBound(-double(limit_), point.x(), double(limit_)),
               qBound(-double(limit_), point.y(), double(limit_))};
    positionPending_ = true;
    emit targetChanged(GalvoProtocol::axisCode(target_.x()), GalvoProtocol::axisCode(target_.y()));
    update();
}
void TrajectoryPreview::dragTo(QPointF pixel)
{
    const double scale = pixelsPerUnit() / GalvoProtocol::FullScaleOffset;
    const QPointF offset = pixel - viewOrigin();
    moveTarget({offset.x() / scale, -offset.y() / scale});
}
void TrajectoryPreview::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton && plotRect().contains(event->position())) {
        if (drawing_) finishStroke();
        dragging_ = false;
        panning_ = true;
        panPosition_ = event->position();
        setFocus(Qt::MouseFocusReason);
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if (panning_) {
        event->accept();
        return;
    }
    if (handDraw_ && event->button() == Qt::LeftButton
        && plotRect().contains(event->position())) {
        setFocus(Qt::MouseFocusReason);
        if (strokes_.size() >= GalvoProtocol::MaxPointsPerFrame / 4) {
            event->accept();
            return;
        }
        strokes_.append(QVector<QPointF>{});
        setPoints({});
        emit strokeChanged();
        drawing_ = true;
        appendStroke(event->position());
        event->accept();
        return;
    }
    if (manual_ && keyboardInput_) {
        setFocus(Qt::MouseFocusReason);
        event->accept();
        return;
    }
    if (!manual_ || !plotRect().contains(event->position())) {
        QWidget::mousePressEvent(event);
        return;
    }
    setFocus(Qt::MouseFocusReason);
    if (event->button() == Qt::RightButton) emit laserToggleRequested();
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        dragTo(event->position());
    }
    event->accept();
}
void TrajectoryPreview::mouseMoveEvent(QMouseEvent* event)
{
    if (panning_) {
        const QPointF delta = event->position() - panPosition_;
        viewCenter_ -= QPointF(delta.x(), -delta.y()) / pixelsPerUnit();
        panPosition_ = event->position();
        update();
        event->accept();
        return;
    }
    if (handDraw_ && drawing_ && (event->buttons() & Qt::LeftButton)) {
        appendStroke(event->position());
        event->accept();
        return;
    }
    if (manual_ && dragging_ && (event->buttons() & Qt::LeftButton)) {
        dragTo(event->position());
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}
void TrajectoryPreview::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::MiddleButton && panning_) {
        panning_ = false;
        unsetCursor();
        event->accept();
        return;
    }
    if (handDraw_ && drawing_ && event->button() == Qt::LeftButton) {
        appendStroke(event->position());
        finishStroke();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) dragging_ = false;
    QWidget::mouseReleaseEvent(event);
}
void TrajectoryPreview::wheelEvent(QWheelEvent* event)
{
    if (handDraw_ || !manual_) {
        if (!plotRect().contains(event->position())) {
            QWidget::wheelEvent(event);
            return;
        }
        const qreal steps = event->angleDelta().y() != 0
            ? event->angleDelta().y() / 120.0 : event->pixelDelta().y() / 60.0;
        zoomAt(zoom_ * qPow(1.25, qBound(-20.0, steps, 20.0)), event->position());
        event->accept();
        return;
    }
    if (!manual_ || keyboardInput_) {
        QWidget::wheelEvent(event);
        return;
    }
    wheelRemainder_ += event->angleDelta().y();
    const int steps = wheelRemainder_ / 120;
    wheelRemainder_ %= 120;
    if (steps) emit brightnessRequested(steps);
    event->accept();
}
void TrajectoryPreview::keyPressEvent(QKeyEvent* event)
{
    if (!manual_ || (!keyboardInput_ && event->key() != Qt::Key_Escape)) {
        QWidget::keyPressEvent(event);
        return;
    }
    switch (event->key()) {
    case Qt::Key_Left: case Qt::Key_Right: case Qt::Key_Up: case Qt::Key_Down:
        heldKeys_.insert(event->key());
        break;
    case Qt::Key_Plus: case Qt::Key_Equal:
        emit brightnessRequested(1);
        break;
    case Qt::Key_Minus:
        emit brightnessRequested(-1);
        break;
    case Qt::Key_Space:
        if (!event->isAutoRepeat()) emit laserToggleRequested();
        break;
    case Qt::Key_Escape:
        resetPosition();
        emit stopRequested();
        break;
    default:
        QWidget::keyPressEvent(event);
        return;
    }
    event->accept();
}
void TrajectoryPreview::keyReleaseEvent(QKeyEvent* event)
{
    if (!event->isAutoRepeat()) heldKeys_.remove(event->key());
    QWidget::keyReleaseEvent(event);
}
void TrajectoryPreview::focusOutEvent(QFocusEvent* event)
{
    if (drawing_) {
        finishStroke();
    }
    heldKeys_.clear();
    dragging_ = false;
    panning_ = false;
    unsetCursor();
    QWidget::focusOutEvent(event);
}

void TrajectoryPreview::setKeyboardInput(bool keyboard)
{
    keyboardInput_ = keyboard;
    heldKeys_.clear();
    dragging_ = false;
    setFocus(Qt::OtherFocusReason);
}

void TrajectoryPreview::setHandDrawMode(bool enabled, int amplitude)
{
    const bool fitView = enabled && (!handDraw_ || amplitude != handDrawAmplitude_);
    const bool leaving = handDraw_ && !enabled;
    handDraw_ = enabled;
    handDrawAmplitude_ = amplitude;
    drawing_ = false;
    limit_ = qMax(1, qRound(GalvoProtocol::FullScaleOffset * amplitude / 100.0));
    if (enabled) {
        setToolTip(QStringLiteral("左键绘制，滚轮以鼠标位置缩放，中键拖动画布；虚线框为扫描范围，重置可适配显示"));
    }
    if (fitView || leaving) resetView();
    update();
}

void TrajectoryPreview::clearStroke()
{
    drawing_ = false;
    strokes_.clear();
    setPoints({});
    emit strokeChanged();
}

void TrajectoryPreview::appendStroke(QPointF pixel)
{
    const double scale = strokeScale();
    if (scale <= 0) return;
    const QPointF offset = pixel - viewOrigin();
    const QPointF point(qBound(-1.0, offset.x() / scale, 1.0),
                        qBound(-1.0, -offset.y() / scale, 1.0));
    if (strokes_.isEmpty()) return;
    auto& stroke = strokes_.last();
    if (!stroke.isEmpty() && QLineF(stroke.last(), point).length() * scale < 0.75) return;
    if (stroke.size() >= GalvoProtocol::MaxPointsPerFrame) return;
    stroke.append(point);
    update();
}

double TrajectoryPreview::strokeScale() const
{
    return pixelsPerUnit() * limit_ / GalvoProtocol::FullScaleOffset;
}

void TrajectoryPreview::finishStroke()
{
    drawing_ = false;
    auto& stroke = strokes_.last();
    if (stroke.size() < 2) {
        strokes_.removeLast();
    } else if (const double scale = strokeScale(); scale > 0) {
        const auto snap = [this, scale](QPointF point) {
            constexpr double SnapPixels = 4.0;
            QPointF nearest = point;
            double distance = SnapPixels / scale;
            for (qsizetype i = 0; i + 1 < strokes_.size(); ++i) {
                const auto& previous = strokes_[i];
                if (previous.size() < 2) {
                    continue;
                }
                for (const auto endpoint : {previous.first(), previous.last()}) {
                    const double gap = QLineF(point, endpoint).length();
                    if (gap < distance) {
                        nearest = endpoint;
                        distance = gap;
                    }
                }
            }
            return nearest;
        };
        const auto first = snap(stroke.first());
        const auto last = snap(stroke.last());
        if (stroke.size() > 2 || first != last) {
            stroke.first() = first;
            stroke.last() = last;
        }
    }
    update();
    emit strokeChanged();
}

HandDrawTrajectory TrajectoryPreview::strokeTrajectory(int count, int amplitude, bool closed,
                                                        int startHold, int endHold) const
{
    if (drawing_) {
        return {};
    }
    return buildHandDrawTrajectory(strokes_, count, amplitude, closed, startHold, endHold);
}

int TrajectoryPreview::strokeCount() const
{
    int count = 0;
    for (const auto& stroke : strokes_) if (stroke.size() >= 2) ++count;
    return count;
}

void TrajectoryPreview::undoStroke()
{
    drawing_ = false;
    if (!strokes_.isEmpty()) strokes_.removeLast();
    setPoints({});
    emit strokeChanged();
}

void TrajectoryPreview::setGatedPoints(const QVector<GalvoProtocol::Point>& points)
{
    setPoints(points);
    gated_ = true;
}

void TrajectoryPreview::setTargetPosition(quint16 x, quint16 y)
{
    if (manual_) moveTarget(QPointF(int(x) - GalvoProtocol::Center, int(y) - GalvoProtocol::Center));
}
