#include "drawingcontrols.h"
#include "control/cubetrajectory.h"
#include "control/galvoprotocol.h"
#include "control/texttrajectory.h"

#include "ElaComboBox.h"
#include "ElaPlainTextEdit.h"
#include "ElaPushButton.h"
#include "ElaSlider.h"
#include "ElaSpinBox.h"
#include "ElaText.h"
#include "ElaToggleSwitch.h"

#include <QFormLayout>
#include <QHBoxLayout>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QtMath>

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
    setMinimumWidth(300);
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
    amplitude_->setToolTip(QStringLiteral("100% 覆盖每轴 0–65535，中心 32768；最大偏移 %1 码")
                               .arg(GalvoProtocol::FullScaleOffset));
    amplitude_->setRange(1, 100);
    amplitude_->setSuffix(QStringLiteral("%"));
    amplitude_->setValue(20);

    scan->addRow(new ElaText(QStringLiteral("目标帧率"), 14, this), targetFps_);
    scan->addRow(new ElaText(QStringLiteral("扫描幅度"), 14, this), amplitude_);
    rotationRpm_ = new ElaSpinBox(this);
    rotationRpm_->setFixedWidth(ScanInputWidth);
    rotationRpm_->setAccessibleName(QStringLiteral("旋转速度"));
    rotationRpm_->setRange(CubeTrajectory::MinRpm, CubeTrajectory::MaxRpm);
    rotationRpm_->setValue(CubeTrajectory::DefaultRpm);
    rotationRpm_->setSuffix(QStringLiteral(" 转/分"));
    scan->addRow(new ElaText(QStringLiteral("旋转速度"), 14, this), rotationRpm_);
    connect(rotationRpm_, &ElaSpinBox::valueChanged, this, &DrawingControls::scanParametersChanged);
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
    // Keep mode identifiers stable when changing the display order.
    drawingType->addItem(QStringLiteral("定点绘制"), 5);
    drawingType->addItem(QStringLiteral("示例图案"), 0);
    drawingType->addItem(QStringLiteral("键鼠轨迹"), 1);
    drawingType->addItem(QStringLiteral("手绘图案"), 2);
    drawingType->addItem(QStringLiteral("文本输入"), 6);
    drawingType->addItem(QStringLiteral("静态图片"), 3);
    drawingType->addItem(QStringLiteral("动态画面"), 4);
    drawingType->setCurrentIndex(0);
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

    auto* textTools = new QWidget(this);
    auto* textLayout = new QVBoxLayout(textTools);
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(6);
    textLayout->addWidget(new ElaText(QStringLiteral("绘制文本"), 14, textTools));
    textInput_ = new ElaPlainTextEdit(textTools);
    textInput_->setAccessibleName(QStringLiteral("绘制文本"));
    textInput_->setPlaceholderText(QStringLiteral("请输入要绘制的文字，支持换行"));
    textInput_->setFixedHeight(72);
    textLayout->addWidget(textInput_);
    auto* textOptions = new QHBoxLayout;
    textStyle_ = new ElaComboBox(textTools);
    textStyle_->setAccessibleName(QStringLiteral("文字字形"));
    textStyle_->addItem(QStringLiteral("自动字形"), int(TextStyle::Automatic));
    textStyle_->addItem(QStringLiteral("单线字"), int(TextStyle::SingleLine));
    textStyle_->addItem(QStringLiteral("轮廓字"), int(TextStyle::Outline));
    textStyle_->setToolTip(QStringLiteral("自动字形优先使用单线字，中文和其他字符使用系统字形轮廓"));
    textSpacing_ = new ElaSpinBox(textTools);
    textSpacing_->setAccessibleName(QStringLiteral("字间距"));
    textSpacing_->setRange(90, 180);
    textSpacing_->setValue(100);
    textSpacing_->setSuffix(QStringLiteral("%"));
    textSpacing_->setFixedWidth(105);
    textOptions->addWidget(textStyle_, 1);
    textOptions->addWidget(new ElaText(QStringLiteral("字间距"), 14, textTools));
    textOptions->addWidget(textSpacing_);
    textLayout->addLayout(textOptions);
    connect(textStyle_, &ElaComboBox::currentIndexChanged, this, &DrawingControls::drawingTextChanged);
    connect(textSpacing_, &ElaSpinBox::valueChanged, this, &DrawingControls::drawingTextChanged);
    layout->addWidget(textTools);
    textTools->hide();
    connect(textInput_, &ElaPlainTextEdit::textChanged, this, &DrawingControls::drawingTextChanged);

    auto* actions = new QHBoxLayout;
    auto* generate = new ElaPushButton(QStringLiteral("生成轨迹"), this);
    send_ = new ElaPushButton(QStringLiteral("发送扫描"), this);
    send_->setEnabled(false);
    connect(generate, &ElaPushButton::clicked, this, &DrawingControls::generateRequested);
    connect(send_, &ElaPushButton::clicked, this, &DrawingControls::scanRequested);
    actions->addWidget(generate, 1);
    actions->addWidget(send_, 1);

    layout->addStretch();
    auto* handTools = new QWidget(this);
    auto* handLayout = new QVBoxLayout(handTools);
    handLayout->setContentsMargins(0, 0, 0, 0);
    auto* clearStroke = new ElaPushButton(QStringLiteral("清空手绘"), handTools);
    closeStroke_ = new ElaPushButton(QStringLiteral("闭合路径"), handTools);
    closeStroke_->setCheckable(true);
    auto* undo = new ElaPushButton(QStringLiteral("撤销上一笔"), handTools);
    handLayout->addWidget(undo);
    connect(undo, &ElaPushButton::clicked, this, &DrawingControls::strokeUndoRequested);
    handLayout->addWidget(clearStroke);
    handLayout->addWidget(closeStroke_);
    auto* timingTools = new QWidget(this);
    auto* timingLayout = new QVBoxLayout(timingTools);
    timingLayout->setContentsMargins(0, 0, 0, 0);
    auto* delays = parameterForm();
    onDelay_ = new ElaSpinBox(timingTools);
    offDelay_ = new ElaSpinBox(timingTools);
    onDelay_->setAccessibleName(QStringLiteral("开光等待"));
    offDelay_->setAccessibleName(QStringLiteral("关光等待"));
    for (auto* delay : {onDelay_, offDelay_}) {
        delay->setMinimumWidth(190);
        delay->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        delay->setRange(0, 255);
        delay->setValue(1);
        delay->setSuffix(QStringLiteral(" ×40µs"));
        connect(delay, &ElaSpinBox::valueChanged, this, &DrawingControls::strokeOptionsChanged);
    }
    delays->addRow(new ElaText(QStringLiteral("开光等待"), 14, timingTools), onDelay_);
    delays->addRow(new ElaText(QStringLiteral("关光等待"), 14, timingTools), offDelay_);
    timingLayout->addLayout(delays);

    auto* holds = new QHBoxLayout;
    const auto addHold = [this, timingTools, holds](const QString& label, const QString& tooltip) {
        auto* column = new QVBoxLayout;
        column->addWidget(new ElaText(label, 14, timingTools));
        auto* hold = new ElaSpinBox(timingTools);
        hold->setAccessibleName(label);
        hold->setToolTip(tooltip);
        hold->setRange(0, 255);
        hold->setValue(1);
        hold->setSuffix(QStringLiteral(" ×40µs"));
        hold->setMinimumWidth(126);
        hold->setMaximumWidth(QWIDGETSIZE_MAX);
        hold->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(hold, &ElaSpinBox::valueChanged, this, &DrawingControls::strokeOptionsChanged);
        column->addWidget(hold);
        holds->addLayout(column, 1);
        return hold;
    };
    startHold_ = addHold(QStringLiteral("起笔保持"), QStringLiteral("出光后在起点额外停留的拍数"));
    endHold_ = addHold(QStringLiteral("收笔保持"), QStringLiteral("在终点继续出光的拍数"));
    timingLayout->addLayout(holds);
    strokeStatus_ = new ElaText(QStringLiteral("0 笔"), 13, timingTools);
    strokeStatus_->setWordWrap(true);
    timingLayout->addWidget(strokeStatus_);
    layout->addWidget(handTools);
    layout->addWidget(timingTools);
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
    auto* pointTools = new QWidget(this);
    auto* pointLayout = new QVBoxLayout(pointTools);
    pointLayout->setContentsMargins(0, 0, 0, 0);
    auto* coordinateForm = parameterForm();
    xCoordinate_ = new ElaSpinBox(pointTools);
    yCoordinate_ = new ElaSpinBox(pointTools);
    xCoordinate_->setAccessibleName(QStringLiteral("X坐标"));
    yCoordinate_->setAccessibleName(QStringLiteral("Y坐标"));
    for (auto* coordinate : {xCoordinate_, yCoordinate_}) {
        coordinate->setRange(0, 65535);
        coordinate->setValue(GalvoProtocol::Center);
        coordinate->setKeyboardTracking(false);
    }
    coordinateForm->addRow(new ElaText(QStringLiteral("X"), 14, pointTools), xCoordinate_);
    coordinateForm->addRow(new ElaText(QStringLiteral("Y"), 14, pointTools), yCoordinate_);
    pointLayout->addLayout(coordinateForm);
    auto* center = new ElaPushButton(QStringLiteral("回中心"), pointTools);
    pointLayout->addWidget(center);
    layout->addWidget(pointTools);
    const auto submitPosition = [this] {
        emit coordinateRequested(xCoordinate_->value(), yCoordinate_->value());
    };
    connect(xCoordinate_, &ElaSpinBox::valueChanged, this, submitPosition);
    connect(yCoordinate_, &ElaSpinBox::valueChanged, this, submitPosition);
    connect(center, &ElaPushButton::clicked, this, [this] {
        setTargetPosition(GalvoProtocol::Center, GalvoProtocol::Center);
        emit coordinateRequested(GalvoProtocol::Center, GalvoProtocol::Center);
    });
    const auto updateCoordinateRange = [this] {
        const int offset = qRound(GalvoProtocol::FullScaleOffset * amplitudePercent() / 100.0);
        const int minimum = GalvoProtocol::axisCode(-offset);
        const int maximum = GalvoProtocol::axisCode(offset);
        const int previousX = xCoordinate_->value();
        const int previousY = yCoordinate_->value();
        {
            const QSignalBlocker blockX(xCoordinate_);
            const QSignalBlocker blockY(yCoordinate_);
            xCoordinate_->setRange(minimum, maximum);
            yCoordinate_->setRange(minimum, maximum);
        }
        if (drawingMode() == 5 && (previousX != xCoordinate_->value() || previousY != yCoordinate_->value()))
            emit coordinateRequested(xCoordinate_->value(), yCoordinate_->value());
    };
    connect(amplitude_, &ElaSpinBox::valueChanged, this, updateCoordinateRange);
    updateCoordinateRange();
    const auto updateDrawingMode = [this, pattern, handTools, inputSwitch, generate, pointTools, textTools, timingTools, scan] {
        const int mode = drawingMode();
        pointTools->setVisible(mode == 5);
        pattern->setVisible(mode == 0);
        handTools->setVisible(mode == 2);
        inputSwitch->setVisible(mode == 1);
        textTools->setVisible(mode == 6);
        timingTools->setVisible(mode == 2 || mode == 6);
        generate->setEnabled(mode == 0 || mode == 2 || mode == 4 || mode == 6);
        generate->setText(mode == 4 ? QStringLiteral("重播预览") : QStringLiteral("生成轨迹"));
        scan->setRowVisible(rotationRpm_, mode == 4);
        targetFps_->setToolTip(mode == 4 ? QStringLiteral("每秒的正方体姿态数") : QString());
        emit examplePatternSelected(mode == 0);
        emit drawingModeChanged(mode);
    };
    connect(drawingType, &ElaComboBox::currentIndexChanged, this, updateDrawingMode);
    updateDrawingMode();
    layout->addLayout(actions);
}

int DrawingControls::targetFps() const
{
    return targetFps_->value();
}

int DrawingControls::rotationRpm() const
{
    return rotationRpm_->value();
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


int DrawingControls::drawingMode() const { return drawingType_->currentData().toInt(); }
QString DrawingControls::drawingText() const { return textInput_->toPlainText(); }

TextStyle DrawingControls::textStyle() const
{
    return static_cast<TextStyle>(textStyle_->currentData().toInt());
}

int DrawingControls::textSpacing() const
{
    return textSpacing_->value();
}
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

void DrawingControls::setTargetPosition(quint16 x, quint16 y)
{
    const QSignalBlocker blockX(xCoordinate_);
    const QSignalBlocker blockY(yCoordinate_);
    xCoordinate_->setValue(x);
    yCoordinate_->setValue(y);
}

int DrawingControls::onDelay() const { return onDelay_->value(); }
int DrawingControls::offDelay() const { return offDelay_->value(); }
int DrawingControls::startHold() const { return startHold_->value(); }
int DrawingControls::endHold() const { return endHold_->value(); }

void DrawingControls::setStrokeDelaysEnabled(bool enabled)
{
    onDelay_->setEnabled(enabled);
    offDelay_->setEnabled(enabled);
}

void DrawingControls::setStrokeStatus(const QString& text) { strokeStatus_->setText(text); }
