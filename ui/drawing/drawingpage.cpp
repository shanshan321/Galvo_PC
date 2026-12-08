#include "drawingpage.h"
#include "drawingcontrols.h"
#include "trajectorypreview.h"
#include "control/galvocontroller.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaText.h"
#include "ElaTheme.h"
#include "ElaToolButton.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace {
ElaToolButton* makeToolButton(ElaIconType::IconName icon, const QString& name, QWidget* parent)
{
    auto* button = new ElaToolButton(parent);
    button->setElaIcon(icon);
    button->setIconSize(QSize(16, 16));
    button->setFixedSize(34, 34);
    button->setToolTip(name);
    button->setAccessibleName(name);
    return button;
}

void applyTheme(QWidget* page, ElaThemeType::ThemeMode theme)
{
    const bool dark = theme == ElaThemeType::Dark;
    page->setStyleSheet(QStringLiteral(
        "QFrame#drawingPanel { background: %1; border: 1px solid %2; border-radius: 7px; }"
        "QFrame#drawingDivider { background: %2; border: none; }"
    ).arg(dark ? QStringLiteral("#272727") : QStringLiteral("#FFFFFF"),
          dark ? ElaThemeColor(theme, PopupBorder).name() : QStringLiteral("#D7E1EA")));
}
}

QWidget* DrawingPage::createToolbar()
{
    auto* toolbar = new QWidget(this);
    auto* layout = new QHBoxLayout(toolbar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* title = new ElaText(QStringLiteral("画图模式"), 16, toolbar);
    title->setIsBold(true);
    ports_ = new ElaComboBox(toolbar);
    ports_->setAccessibleName(QStringLiteral("串口"));
    ports_->setToolTip(QStringLiteral("选择 GalvoBridge 的应用 USB CDC 串口"));
    ports_->setFixedSize(150, 34);
    refresh_ = makeToolButton(ElaIconType::ArrowRotateRight, QStringLiteral("刷新串口"), toolbar);
    connectButton_ = new ElaPushButton(QStringLiteral("连接"), toolbar);
    connectButton_->setFixedSize(80, 34);

    stop_ = new ElaPushButton(QStringLiteral("停止扫描"), toolbar);
    stop_->setFixedSize(100, 34);

    layout->addWidget(title);
    layout->addSpacing(10);
    layout->addWidget(ports_);
    layout->addWidget(refresh_);
    layout->addWidget(connectButton_);
    layout->addStretch();
    layout->addWidget(stop_);
    return toolbar;
}

QFrame* DrawingPage::createPreviewPanel()
{
    auto* panel = new QFrame(this);
    panel->setObjectName(QStringLiteral("drawingPanel"));
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    auto* toolbar = new QHBoxLayout;
    toolbar->setContentsMargins(12, 10, 12, 10);
    toolbar->setSpacing(8);
    auto* pointCount = new ElaText(panel);
    pointCount->setTextPixelSize(14);
    auto* estimatedFps = new ElaText(panel);
    estimatedFps->setTextPixelSize(14);
    const auto updatePreviewMetrics = [controls = controls_, pointCount, estimatedFps] {
        const int points = GalvoProtocol::pointsForFps(controls->targetFps());
        const double fpsEstimate = double(GalvoProtocol::PointsPerSecond) / points;
        pointCount->setText(QStringLiteral("每帧点数  %1").arg(points));
        estimatedFps->setText((controls->drawingMode() == 2
            ? QStringLiteral("基准帧率  %1 FPS（未计等待）")
            : QStringLiteral("预计帧率  %1 FPS")).arg(fpsEstimate, 0, 'f', 1));
    };
    connect(controls_, &DrawingControls::scanParametersChanged, panel, updatePreviewMetrics);
    connect(controls_, &DrawingControls::drawingModeChanged, panel, updatePreviewMetrics);
    updatePreviewMetrics();

    auto* original = new ElaPushButton(QStringLiteral("原图"), panel);
    original->setFixedSize(62, 32);
    original->setEnabled(false);
    scanPathButton_ = new ElaPushButton(QStringLiteral("扫描轨迹"), panel);
    scanPathButton_->setFixedSize(96, 32);
    scanPathButton_->setToolTip(QStringLiteral("用 1 秒动画预览扫描顺序，点击可重新播放"));
    scanPathButton_->setEnabled(false);

    toolbar->addWidget(pointCount);
    toolbar->addSpacing(10);
    toolbar->addWidget(estimatedFps);
    toolbar->addStretch();
    toolbar->addWidget(original);
    toolbar->addWidget(scanPathButton_);
    layout->addLayout(toolbar);

    auto* divider = new QFrame(panel);
    divider->setObjectName(QStringLiteral("drawingDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    preview_ = new TrajectoryPreview(panel);
    layout->addWidget(preview_, 1);
    connect(scanPathButton_, &ElaPushButton::clicked, preview_, &TrajectoryPreview::animateScanPath);
    return panel;
}

DrawingPage::DrawingPage(GalvoController& controller, QWidget* parent)
    : QWidget(parent), controller_(controller)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 6, 14, 6);
    layout->setSpacing(6);
    layout->addWidget(createToolbar());

    auto* body = new QHBoxLayout;
    body->setSpacing(10);
    controls_ = new DrawingControls(this);
    body->addWidget(createPreviewPanel(), 1);
    body->addWidget(controls_);
    layout->addLayout(body, 1);

    connect(refresh_, &ElaToolButton::clicked, this, &DrawingPage::refreshPorts);
    connect(ports_, &ElaComboBox::currentIndexChanged, this, &DrawingPage::updateDeviceControls);
    connect(connectButton_, &ElaPushButton::clicked, this, [this] {
        if (controller_.isOpen()) {
            controller_.disconnectPort();
        } else {
            controller_.openPort(ports_->currentData().toString(), controls_->brightnessPercent());
        }
    });
    connect(stop_, &ElaPushButton::clicked, &controller_, &GalvoController::stop);
    connect(controls_, &DrawingControls::laserRequested, this, [this](bool enabled) {
        if (controls_->drawingMode() == 1 || controls_->drawingMode() == 5) {
            desiredLaser_ = enabled;
            laserPending_ = true;
        } else {
            controller_.setLaserEnabled(enabled);
        }
    });
    connect(controls_, &DrawingControls::brightnessChanged, this, [this](int percent) {
        if (controls_->drawingMode() == 1 || controls_->drawingMode() == 5) brightnessPending_ = true;
        else controller_.setBrightness(percent);
    });
    connect(preview_, &TrajectoryPreview::brightnessRequested, controls_, &DrawingControls::adjustBrightness);
    connect(preview_, &TrajectoryPreview::laserToggleRequested, this, [this] {
        if (controller_.isOpen() && !controller_.isStopping() && !controller_.isDisconnecting()) {
            desiredLaser_ = !desiredLaser_;
            laserPending_ = true;
            updateDeviceControls();
        }
    });
    connect(controls_, &DrawingControls::coordinateRequested, preview_, &TrajectoryPreview::setTargetPosition);
    connect(preview_, &TrajectoryPreview::targetChanged, controls_, &DrawingControls::setTargetPosition);
    connect(preview_, &TrajectoryPreview::positionRequested, this, [this](quint16 x, quint16 y) {
        if (controller_.isOpen() && !controller_.isStopping() && !controller_.isDisconnecting()) {
            manualPoint_ = {x, y};
            positionPending_ = true;
        }
    });
    const auto resetManual = [this] {
        positionPending_ = brightnessPending_ = laserPending_ = false;
        desiredLaser_ = false;
        preview_->resetPosition();
        controller_.stop();
    };
    connect(preview_, &TrajectoryPreview::stopRequested, this, resetManual);
    connect(stop_, &ElaPushButton::clicked, this, resetManual);
    connect(controls_, &DrawingControls::drawingModeChanged, this, [this, resetManual](int mode) {
        resetManual();
        preview_->setManualMode((mode == 1 || mode == 5), controls_->amplitudePercent());
        preview_->setHandDrawMode(mode == 2, controls_->amplitudePercent());
        if (mode == 1) preview_->setFocus();
    });
    connect(&controller_, &GalvoController::disconnected, this, [this] {
        positionPending_ = brightnessPending_ = laserPending_ = false;
        desiredLaser_ = false;
        preview_->resetPosition();
    });
    auto* manualSender = new QTimer(this);
    manualSender->setInterval(10);
    connect(manualSender, &QTimer::timeout, this, [this] {
        if ((controls_->drawingMode() != 1 && controls_->drawingMode() != 5) || !controller_.isOpen() || controller_.isBusy()
            || controller_.isStopping() || controller_.isDisconnecting()) return;
        if (laserPending_ && !desiredLaser_) {
            laserPending_ = false;
            controller_.setLaserEnabled(false);
        } else if (brightnessPending_) {
            brightnessPending_ = false;
            controller_.setBrightness(controls_->brightnessPercent());
        } else if (positionPending_) {
            positionPending_ = false;
            controller_.sendPosition(manualPoint_);
        } else if (laserPending_) {
            laserPending_ = false;
            controller_.setLaserEnabled(desiredLaser_);
        }
    });
    manualSender->start();
    connect(controls_, &DrawingControls::generateRequested, this, &DrawingPage::generateTrajectory);
    connect(controls_, &DrawingControls::keyboardInputChanged, preview_, &TrajectoryPreview::setKeyboardInput);
    connect(controls_, &DrawingControls::strokeCleared, preview_, &TrajectoryPreview::clearStroke);
    connect(controls_, &DrawingControls::strokeUndoRequested, preview_, &TrajectoryPreview::undoStroke);
    const auto invalidateStroke = [this] {
        if (controls_->drawingMode() == 2) {
            points_.clear();
            updateTrajectoryPreview();
        }
    };
    connect(preview_, &TrajectoryPreview::strokeChanged, this, invalidateStroke);
    connect(controls_, &DrawingControls::strokeOptionsChanged, this, invalidateStroke);
    connect(controls_, &DrawingControls::scanRequested, this, [this] {
        if (controls_->drawingMode() == 2) {
            controller_.sendGatedScan(points_, controls_->onDelay(), controls_->offDelay());
        } else {
            controller_.sendScan(points_);
        }
    });
    connect(controls_, &DrawingControls::examplePatternSelected, this, [this](bool selected) {
        if (selected) {
            generateTrajectory();
        } else {
            points_.clear();
            updateTrajectoryPreview();
        }
    });
    connect(controls_, &DrawingControls::scanParametersChanged, this, [this] {
        points_.clear();
        if (controls_->drawingMode() == 1 || controls_->drawingMode() == 5)
            preview_->setManualMode(true, controls_->amplitudePercent());
        if (controls_->drawingMode() == 2)
            preview_->setHandDrawMode(true, controls_->amplitudePercent());
        updateTrajectoryPreview();
    });
    connect(&controller_, &GalvoController::stateChanged, this, &DrawingPage::updateDeviceControls);
    connect(&controller_, &GalvoController::disconnected, this, &DrawingPage::refreshPorts);
    refreshPorts();
    preview_->setManualMode(controls_->drawingMode() == 5, controls_->amplitudePercent());
    generateTrajectory();

    applyTheme(this, eTheme->getThemeMode());
    connect(eTheme, &ElaTheme::themeModeChanged, this, [this](ElaThemeType::ThemeMode theme) {
        applyTheme(this, theme);
    });
}

void DrawingPage::refreshPorts()
{
    const auto selectedPort = ports_->currentData().toString();
    {
        const QSignalBlocker blocker(ports_);
        ports_->clear();
        const auto availablePorts = QSerialPortInfo::availablePorts();
        ports_->addItem(availablePorts.isEmpty() ? QStringLiteral("未发现串口") : QStringLiteral("选择 COM 口"));
        for (const auto& port : availablePorts) {
            ports_->addItem(port.portName(), port.portName());
            ports_->setItemData(ports_->count() - 1, port.description(), Qt::ToolTipRole);
        }
        ports_->setCurrentIndex(qMax(0, ports_->findData(selectedPort)));
    }
    updateDeviceControls();
}

void DrawingPage::generateTrajectory()
{
    const int count = GalvoProtocol::pointsForFps(controls_->targetFps());
    if (controls_->drawingMode() == 2) {
        points_ = preview_->strokePoints(count, controls_->amplitudePercent(), controls_->closedStroke());
    } else if (controls_->drawingMode() == 0) {
        points_ = GalvoProtocol::shape(controls_->patternIndex(), count, controls_->amplitudePercent());
    } else {
        return;
    }
    updateTrajectoryPreview();
}

void DrawingPage::updateTrajectoryPreview()
{
    if (controls_->drawingMode() == 2) {
        preview_->setGatedPoints(points_);
        controls_->setStrokeStatus(points_.isEmpty()
            ? QStringLiteral("%1 笔 · 点击生成轨迹").arg(preview_->strokeCount())
            : QStringLiteral("%1 笔 · %2 点 · 基准 %3 FPS（未计等待）")
                .arg(preview_->strokeCount()).arg(points_.size())
                .arg(double(GalvoProtocol::PointsPerSecond) / points_.size(), 0, 'f', 1));
    } else {
        preview_->setPoints(points_);
    }
    scanPathButton_->setEnabled(points_.size() > 1);
    updateDeviceControls();
}

void DrawingPage::updateDeviceControls()
{
    const bool connected = controller_.isOpen();
    const bool disconnecting = controller_.isDisconnecting();
    ports_->setEnabled(!connected && ports_->count() > 1);
    refresh_->setEnabled(!connected);
    connectButton_->setText(connected ? QStringLiteral("断开") : QStringLiteral("连接"));
    connectButton_->setEnabled(!disconnecting && (connected || ports_->currentData().isValid()));
    stop_->setEnabled(connected && !controller_.isStopping());
    const bool manual = controls_->drawingMode() == 1 || controls_->drawingMode() == 5;
    controls_->setDeviceState(connected, manual ? controller_.isStopping() || disconnecting : controller_.isBusy(),
                             manual ? desiredLaser_ : controller_.isLaserEnabled(), !manual && !points_.isEmpty());
}
