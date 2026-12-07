#include "drawingcontrols.h"
#include "control/galvoprotocol.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaSlider.h"
#include "ElaSpinBox.h"
#include "ElaText.h"
#include "ElaToggleSwitch.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace {
constexpr int ScanInputWidth = 160;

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
    laserSwitch_ = new ElaToggleSwitch(this);
    laserSwitch_->setAccessibleName(QStringLiteral("激光开关"));
    laserSwitch_->setToolTip(QStringLiteral("显示上位机发送的开关状态，设备无回执"));
    laserSwitch_->setEnabled(false);
    laser->addRow(new ElaText(QStringLiteral("激光开关"), 14, this), laserSwitch_);
    connect(laserSwitch_, &ElaToggleSwitch::toggled, this, &DrawingControls::laserRequested);

    auto* brightnessRow = new QHBoxLayout;
    brightness_ = new ElaSlider(Qt::Horizontal, this);
    brightness_->setAccessibleName(QStringLiteral("亮度"));
    brightness_->setToolTip(QStringLiteral("设置激光 PWM 占空比"));
    brightness_->setRange(0, 100);
    brightness_->setValue(10);
    brightness_->setTracking(false);
    auto* brightnessValue = new ElaText(QStringLiteral("10%"), 14, this);
    brightnessValue->setFixedWidth(39);
    brightnessValue->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    brightnessRow->addWidget(brightness_, 1);
    brightnessRow->addWidget(brightnessValue);
    laser->addRow(new ElaText(QStringLiteral("亮度"), 14, this), brightnessRow);
    const auto showBrightness = [brightnessValue](int value) {
        brightnessValue->setText(QString::number(value) + QLatin1Char('%'));
    };
    connect(brightness_, &ElaSlider::sliderMoved, brightnessValue, showBrightness);
    connect(brightness_, &ElaSlider::valueChanged, brightnessValue, showBrightness);
    connect(brightness_, &ElaSlider::valueChanged, this, &DrawingControls::brightnessChanged);
    layout->addLayout(laser);

    auto* divider = new QFrame(this);
    divider->setObjectName(QStringLiteral("drawingDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    layout->addWidget(sectionTitle(QStringLiteral("扫描参数"), this));
    auto* scan = parameterForm();

    targetFps_ = new ElaSpinBox(this);
    targetFps_->setFixedWidth(ScanInputWidth);
    targetFps_->setAccessibleName(QStringLiteral("目标帧率"));
    targetFps_->setRange(1, 120);
    targetFps_->setSuffix(QStringLiteral(" FPS"));
    targetFps_->setValue(30);
    amplitude_ = new ElaSpinBox(this);
    amplitude_->setFixedWidth(ScanInputWidth);
    amplitude_->setAccessibleName(QStringLiteral("扫描幅度"));
    amplitude_->setToolTip(QStringLiteral("100% 对应协议小圆的半径 %1 个 DAC 码")
                               .arg(GalvoProtocol::SmallCircleRadius));
    amplitude_->setRange(1, 100);
    amplitude_->setSuffix(QStringLiteral("%"));
    amplitude_->setValue(20);

    scan->addRow(new ElaText(QStringLiteral("目标帧率"), 14, this), targetFps_);
    scan->addRow(new ElaText(QStringLiteral("扫描幅度"), 14, this), amplitude_);
    connect(targetFps_, &ElaSpinBox::valueChanged, this, &DrawingControls::scanParametersChanged);
    connect(amplitude_, &ElaSpinBox::valueChanged, this, &DrawingControls::scanParametersChanged);
    layout->addLayout(scan);

    auto* typeDivider = new QFrame(this);
    typeDivider->setObjectName(QStringLiteral("drawingDivider"));
    typeDivider->setFixedHeight(1);
    layout->addWidget(typeDivider);
    layout->addWidget(sectionTitle(QStringLiteral("绘制类型"), this));

    drawingType_ = new ElaComboBox(this);
    auto* drawingType = drawingType_;
    drawingType->addItems({QStringLiteral("示例图案"), QStringLiteral("键鼠轨迹"),
                           QStringLiteral("手绘图案"), QStringLiteral("静态图片"),
                           QStringLiteral("动态画面")});
    drawingType->setAccessibleName(QStringLiteral("绘制类型"));
    drawingType->setFixedSize(126, 32);
    pattern_ = new ElaComboBox(this);
    auto* pattern = pattern_;
    pattern->addItems({QStringLiteral("圆圈"), QStringLiteral("正方形"), QStringLiteral("三角形")});
    connect(pattern, &ElaComboBox::currentIndexChanged, this, &DrawingControls::generateRequested);
    pattern->setAccessibleName(QStringLiteral("示例图案"));
    pattern->setFixedSize(106, 32);
    auto* typeRow = new QHBoxLayout;
    typeRow->addWidget(drawingType);
    typeRow->addWidget(pattern);
    typeRow->addStretch();
    layout->addLayout(typeRow);

    auto* actions = new QHBoxLayout;
    auto* generate = new ElaPushButton(QStringLiteral("生成轨迹"), this);
    send_ = new ElaPushButton(QStringLiteral("发送扫描"), this);
    send_->setEnabled(false);
    connect(drawingType, &ElaComboBox::currentIndexChanged, this, [this, pattern, generate](int index) {
        const bool showExample = index == 0;
        pattern->setVisible(showExample);
        generate->setEnabled(showExample);
        emit examplePatternSelected(showExample);
        emit drawingModeChanged(index);
    });
    connect(generate, &ElaPushButton::clicked, this, &DrawingControls::generateRequested);
    connect(send_, &ElaPushButton::clicked, this, &DrawingControls::scanRequested);
    actions->addWidget(generate, 1);
    actions->addWidget(send_, 1);

    layout->addStretch();
    auto* handTools = new QWidget(this);
    auto* handLayout = new QVBoxLayout(handTools);
    handLayout->setContentsMargins(0, 0, 0, 0);
    auto* instruction = new ElaText(QStringLiteral("按住左键绘制单笔，松开结束；再次绘制替换上一笔"), 13, handTools);
    instruction->setWordWrap(true);
    handLayout->addWidget(instruction);
    auto* clearStroke = new ElaPushButton(QStringLiteral("清空手绘"), handTools);
    closeStroke_ = new ElaPushButton(QStringLiteral("闭合路径"), handTools);
    closeStroke_->setCheckable(true);
    handLayout->addWidget(clearStroke);
    handLayout->addWidget(closeStroke_);
    layout->addWidget(handTools);
    handTools->hide();
    connect(clearStroke, &ElaPushButton::clicked, this, &DrawingControls::strokeCleared);
    connect(closeStroke_, &ElaPushButton::toggled, this, &DrawingControls::strokeOptionsChanged);
    auto* inputSwitch = new ElaPushButton(QStringLiteral("输入方式：鼠标"), this);
    inputSwitch->setCheckable(true);
    inputSwitch->setAccessibleName(QStringLiteral("键鼠输入切换"));
    inputSwitch->hide();
    layout->addWidget(inputSwitch);
    connect(inputSwitch, &ElaPushButton::toggled, this, [this, inputSwitch](bool keyboard) {
        inputSwitch->setText(keyboard ? QStringLiteral("输入方式：键盘") : QStringLiteral("输入方式：鼠标"));
        emit keyboardInputChanged(keyboard);
    });
    connect(drawingType, &ElaComboBox::currentIndexChanged, this,
            [handTools, inputSwitch, generate](int mode) {
        handTools->setVisible(mode == 2);
        inputSwitch->setVisible(mode == 1);
        generate->setEnabled(mode == 0 || mode == 2);
    });
    layout->addLayout(actions);
}

int DrawingControls::targetFps() const
{
    return targetFps_->value();
}

int DrawingControls::amplitudePercent() const
{
    return amplitude_->value();
}

int DrawingControls::brightnessPercent() const
{
    return brightness_->value();
}

void DrawingControls::setDeviceState(bool connected, bool busy, bool laserEnabled, bool hasTrajectory)
{
    laserSwitch_->setEnabled(connected && !busy);
    brightness_->setEnabled(!busy);
    send_->setEnabled(connected && !busy && hasTrajectory);
    if (!busy) {
        const QSignalBlocker blocker(laserSwitch_);
        laserSwitch_->setIsToggled(laserEnabled);
    }
}

int DrawingControls::patternIndex() const { return pattern_->currentIndex(); }


int DrawingControls::drawingMode() const { return drawingType_->currentIndex(); }
void DrawingControls::adjustBrightness(int delta)
{
    if (brightness_->isEnabled()) brightness_->setValue(qBound(0, brightness_->value() + delta, 100));
}
void DrawingControls::toggleLaser()
{
    if (laserSwitch_->isEnabled()) laserSwitch_->setIsToggled(!laserSwitch_->getIsToggled());
}

bool DrawingControls::closedStroke() const
{
    return closeStroke_->isChecked();
}
