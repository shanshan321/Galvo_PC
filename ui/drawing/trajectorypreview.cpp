#include "trajectorypreview.h"

#include "ElaPushButton.h"
#include "ElaTheme.h"
#include "ElaToolButton.h"

#include <QHBoxLayout>
#include <QPainter>
#include <QPolygonF>
#include <QtMath>

TrajectoryPreview::TrajectoryPreview(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(320, 260);
    setAccessibleName(QStringLiteral("轨迹预览"));
    connect(eTheme, &ElaTheme::themeModeChanged, this, [this] { update(); });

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
    auto* reset = new ElaPushButton(QStringLiteral("1:1"), this);
    reset->setFixedSize(38, 32);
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
    points_ = points;
    update();
}

void TrajectoryPreview::setShowScanPath(bool show)
{
    showScanPath_ = show;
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

    if (points_.isEmpty()) {
        return;
    }

    painter.setClipRect(plot);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal pixelsPerCode = pixelsPerUnit / GalvoProtocol::SmallCircleRadius;
    QPolygonF plotPoints;
    plotPoints.reserve(points_.size());
    for (const auto& point : points_) {
        plotPoints.append(origin + QPointF(point.x - GalvoProtocol::Center,
                                           GalvoProtocol::Center - point.y) * pixelsPerCode);
    }

    if (showScanPath_) {
        painter.setPen(QPen(trace, 2));
        painter.drawPolygon(plotPoints);
    } else {
        painter.setPen(QPen(trace, 1.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawPoints(plotPoints);
    }
}
