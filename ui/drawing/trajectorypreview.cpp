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
    reset->setToolTip(QStringLiteral("重置预览缩放"));
    connect(reset, &ElaPushButton::clicked, this, [this] { setZoom(1.0); });
    tools->addWidget(reset, 0, Qt::AlignBottom);
    addZoomButton(ElaIconType::MagnifyingGlassPlus, QStringLiteral("放大预览"), 1.25);
}

void TrajectoryPreview::setZoom(qreal zoom)
{
    zoom_ = qBound(0.6, zoom, 3.0);
    update();
}

void TrajectoryPreview::setPoints(const QVector<GalvoProtocol::Point>& points)
{
    scanAnimation_.stop();
    showScanPath_ = false;
    points_ = points;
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

    const QRectF plot = QRectF(rect()).adjusted(53, 23, -23, -56);
    const QPointF origin = plot.center();
    const qreal pixelsPerUnit = qMin(plot.width(), plot.height()) * 0.45 * zoom_;
    qreal tickStep = 0.1;
    while (tickStep * pixelsPerUnit < 34.0) {
        tickStep *= 2.0;
    }
    const qreal gridSpacing = pixelsPerUnit * tickStep;
    const int xTicks = qFloor(plot.width() / (2 * gridSpacing));
    const int yTicks = qFloor(plot.height() / (2 * gridSpacing));
    QFont tickFont = font();
    tickFont.setPixelSize(12);
    painter.setFont(tickFont);

    for (int tick = -xTicks; tick <= xTicks; ++tick) {
        const qreal x = origin.x() + tick * gridSpacing;
        painter.setPen(tick == 0 ? axes : grid);
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
        painter.setPen(text);
        painter.drawText(QRectF(x - 20, plot.bottom() + 6, 40, 18), Qt::AlignCenter,
                         QString::number(tick * tickStep, 'f', 1));
    }
    for (int tick = -yTicks; tick <= yTicks; ++tick) {
        const qreal y = origin.y() - tick * gridSpacing;
        painter.setPen(tick == 0 ? axes : grid);
        painter.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
        painter.setPen(text);
        painter.drawText(QRectF(18, y - 9, 29, 18), Qt::AlignRight | Qt::AlignVCenter,
                         QString::number(tick * tickStep, 'f', 1));
    }
    painter.setPen(grid);
    painter.drawRect(plot);
    painter.setPen(text);
    painter.drawText(QRectF(plot.left(), plot.bottom() + 26, plot.width(), 18), Qt::AlignCenter,
                     QStringLiteral("X"));
    painter.drawText(QRectF(3, origin.y() - 9, 15, 18), Qt::AlignCenter, QStringLiteral("Y"));

    if (handDraw_ && !strokes_.isEmpty() && points_.isEmpty()) {
        painter.setClipRect(plot);
        const double scale = pixelsPerUnit * limit_ / GalvoProtocol::FullScaleOffset;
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
                             * (pixelsPerUnit / GalvoProtocol::FullScaleOffset);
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
    const qreal pixelsPerCode = pixelsPerUnit / GalvoProtocol::FullScaleOffset;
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
    const QRectF plot = QRectF(rect()).adjusted(53, 23, -23, -56);
    const double scale = qMin(plot.width(), plot.height()) * 0.45 * zoom_ / GalvoProtocol::FullScaleOffset;
    const QPointF offset = pixel - plot.center();
    moveTarget({offset.x() / scale, -offset.y() / scale});
}
void TrajectoryPreview::mousePressEvent(QMouseEvent* event)
{
    if (handDraw_ && event->button() == Qt::LeftButton
        && QRectF(rect()).adjusted(53, 23, -23, -56).contains(event->position())) {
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
    if (!manual_ || !QRectF(rect()).adjusted(53, 23, -23, -56).contains(event->position())) {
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
    if (handDraw_ && drawing_ && event->button() == Qt::LeftButton) {
        appendStroke(event->position());
        drawing_ = false;
        emit strokeChanged();
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton) dragging_ = false;
    QWidget::mouseReleaseEvent(event);
}
void TrajectoryPreview::wheelEvent(QWheelEvent* event)
{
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
        drawing_ = false;
        emit strokeChanged();
    }
    heldKeys_.clear();
    dragging_ = false;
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
    handDraw_ = enabled;
    drawing_ = false;
    limit_ = qMax(1, qRound(GalvoProtocol::FullScaleOffset * amplitude / 100.0));
    if (enabled) {
        setToolTip(QStringLiteral("按住左键绘制，松开结束一笔；可连续绘制多笔"));
    }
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
    const QRectF plot = QRectF(rect()).adjusted(53, 23, -23, -56);
    const double scale = qMin(plot.width(), plot.height()) * 0.45 * zoom_
                       * limit_ / GalvoProtocol::FullScaleOffset;
    if (scale <= 0) return;
    const QPointF offset = pixel - plot.center();
    const QPointF point(qBound(-1.0, offset.x() / scale, 1.0),
                        qBound(-1.0, -offset.y() / scale, 1.0));
    if (strokes_.isEmpty()) return;
    auto& stroke = strokes_.last();
    if (!stroke.isEmpty() && QLineF(stroke.last(), point).length() < 0.002) return;
    if (stroke.size() >= GalvoProtocol::MaxPointsPerFrame) return;
    stroke.append(point);
    update();
}

QVector<GalvoProtocol::Point> TrajectoryPreview::strokePoints(int count, int amplitude, bool closed) const
{
    if (drawing_ || count < 2 || count > GalvoProtocol::MaxPointsPerFrame) return {};
    QVector<QVector<QPointF>> valid;
    for (const auto& stroke : strokes_) {
        if (stroke.size() < 2) continue;
        auto path = stroke;
        if (closed && path.last() != path.first()) path.append(path.first());
        valid.append(path);
    }
    if (valid.isEmpty()) return {};

    // Alternate lit strokes and blank travel paths, including the return to the first stroke.
    QVector<QVector<QPointF>> paths;
    QVector<double> lengths;
    double totalLength = 0;
    for (qsizetype i = 0; i < valid.size(); ++i) {
        paths.append(valid[i]);
        paths.append(QVector<QPointF>{valid[i].last(), valid[(i + 1) % valid.size()].first()});
    }
    for (const auto& path : paths) {
        double length = 0;
        for (qsizetype i = 1; i < path.size(); ++i) length += QLineF(path[i - 1], path[i]).length();
        lengths.append(length);
        totalLength += length;
    }
    if (totalLength <= 0) return {};
    // At least one segment per path and a final blank endpoint.
    const int size = qMax(count, int(paths.size()) + 1);
    if (size > GalvoProtocol::MaxPointsPerFrame) return {};
    const int extra = size - int(paths.size()) - 1;
    const double radius = GalvoProtocol::FullScaleOffset * qBound(1, amplitude, 100) / 100.0;
    QVector<GalvoProtocol::Point> points;
    points.reserve(size);
    double cumulativeLength = 0;
    int allocated = 0;
    for (qsizetype pathIndex = 0; pathIndex < paths.size(); ++pathIndex) {
        const auto& path = paths[pathIndex];
        cumulativeLength += lengths[pathIndex];
        const int cumulativeExtra = pathIndex + 1 == paths.size()
            ? extra : qRound(extra * cumulativeLength / totalLength);
        const int steps = 1 + cumulativeExtra - allocated;
        allocated = cumulativeExtra;
        QVector<double> distances{0.0};
        for (qsizetype i = 1; i < path.size(); ++i)
            distances.append(distances.last() + QLineF(path[i - 1], path[i]).length());
        qsizetype segment = 1;
        for (int i = 0; i < steps; ++i) {
            const double distance = lengths[pathIndex] * i / steps;
            while (segment < path.size() - 1 && distances[segment] <= distance) ++segment;
            const double span = distances[segment] - distances[segment - 1];
            const double fraction = span > 0 ? (distance - distances[segment - 1]) / span : 0;
            const QPointF point = path[segment - 1] * (1 - fraction) + path[segment] * fraction;
            points.append({GalvoProtocol::axisCode(point.x() * radius),
                           GalvoProtocol::axisCode(point.y() * radius), pathIndex % 2 == 0});
        }
    }
    points.append({points.first().x, points.first().y, false});
    return points;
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
