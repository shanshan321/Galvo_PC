#include "drawingcontrols.h"

#include "ElaPushButton.h"
#include "ElaSlider.h"
#include "ElaSpinBox.h"
#include "ElaText.h"
#include "ElaToggleSwitch.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QtMath>

namespace {
constexpr double NominalPointsPerSecond = 25000.0;

ElaText* sectionTitle(const QString& label, QWidget* parent)
{
    auto* title = new ElaText(label, 17, parent);
    title->setIsBold(true);
    return title;
}

QFormLayout* parameterForm()
{
    auto* layout = new QFormLayout;
    layout->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    layout->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    layout->setHorizontalSpacing(16);
    layout->setVerticalSpacing(9);
    return layout;
}
}

DrawingControls::DrawingControls(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("drawingPanel"));
    setFixedWidth(320);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(17, 16, 17, 16);
    layout->setSpacing(12);
    layout->addWidget(sectionTitle(QStringLiteral("激光控制"), this));

    auto* laser = parameterForm();
    auto* laserSwitch = new ElaToggleSwitch(this);
    laserSwitch->setAccessibleName(QStringLiteral("激光开关"));
    laserSwitch->setEnabled(false);
    laser->addRow(new ElaText(QStringLiteral("激光开关"), 14, this), laserSwitch);

    auto* brightnessRow = new QHBoxLayout;
    auto* brightness = new ElaSlider(Qt::Horizontal, this);
    brightness->setAccessibleName(QStringLiteral("亮度"));
    brightness->setRange(0, 100);
    brightness->setValue(10);
    auto* brightnessValue = new ElaText(QStringLiteral("10%"), 14, this);
    brightnessValue->setFixedWidth(39);
    brightnessValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    brightnessRow->addWidget(brightness, 1);
    brightnessRow->addWidget(brightnessValue);
    laser->addRow(new ElaText(QStringLiteral("亮度"), 14, this), brightnessRow);
    connect(brightness, &ElaSlider::valueChanged, brightnessValue, [brightnessValue](int value) {
        brightnessValue->setText(QString::number(value) + QLatin1Char('%'));
    });
    layout->addLayout(laser);

    auto* divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("drawingDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    layout->addWidget(sectionTitle(QStringLiteral("扫描参数"), this));
    auto* scan = parameterForm();

    auto* targetFps = new ElaSpinBox(this);
    targetFps->setAccessibleName(QStringLiteral("目标帧率"));
    targetFps->setRange(1, 120);
    targetFps->setSuffix(QStringLiteral(" FPS"));
    targetFps->setValue(30);
    auto* pointCount = new ElaText(this);
    pointCount->setTextPixelSize(14);
    auto* estimatedFps = new ElaText(this);
    estimatedFps->setTextPixelSize(14);
    auto* amplitude = new ElaSpinBox(this);
    amplitude->setAccessibleName(QStringLiteral("扫描幅度"));
    amplitude->setRange(1, 100);
    amplitude->setSuffix(QStringLiteral("%"));
    amplitude->setValue(20);

    scan->addRow(new ElaText(QStringLiteral("目标帧率"), 14, this), targetFps);
    scan->addRow(new ElaText(QStringLiteral("每帧点数"), 14, this), pointCount);
    scan->addRow(new ElaText(QStringLiteral("预计帧率"), 14, this), estimatedFps);
    scan->addRow(new ElaText(QStringLiteral("扫描幅度"), 14, this), amplitude);
    const auto updatePreviewMetrics = [pointCount, estimatedFps](int fps) {
        const int points = qRound(NominalPointsPerSecond / fps);
        pointCount->setText(QString::number(points));
        estimatedFps->setText(QStringLiteral("%1 FPS").arg(NominalPointsPerSecond / points, 0, 'f', 1));
    };
    connect(targetFps, &ElaSpinBox::valueChanged, this, updatePreviewMetrics);
    updatePreviewMetrics(targetFps->value());
    layout->addLayout(scan);

    auto* actions = new QHBoxLayout;
    auto* generate = new ElaPushButton(QStringLiteral("生成轨迹"), this);
    generate->setFixedHeight(36);
    generate->setEnabled(false);
    auto* send = new QPushButton(QStringLiteral("发送扫描"), this);
    send->setObjectName(QStringLiteral("drawingSend"));
    send->setFixedHeight(36);
    send->setEnabled(false);
    actions->addWidget(generate, 1);
    actions->addWidget(send, 1);

    layout->addStretch();
    layout->addLayout(actions);
    layout->addStretch();
}
