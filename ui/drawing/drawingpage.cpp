#include "drawingpage.h"
#include "ui/tracking/trackingpage.h"
#include <QStackedWidget>
#include "drawingcontrols.h"
#include "trajectorypreview.h"
#include "scanorientationtoolbar.h"
#include "control/cubetrajectory.h"
#include "control/galvocontroller.h"
#include "control/texttrajectory.h"

#include "ElaComboBox.h"
#include "ElaPushButton.h"
#include "ElaScrollArea.h"
#include "ElaText.h"
#include "ElaTheme.h"
#include "ElaToolButton.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <utility>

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
    modeTitle_ = title;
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
    auto* query = new ElaPushButton("查询状态",toolbar);
    layout->addWidget(query);
    layout->addWidget(stop_);
    stopTracking_ = new ElaPushButton("停止跟踪",toolbar);
    layout->addWidget(stopTracking_);
    query->setEnabled(false);
    connect(query,&QPushButton::clicked,this,[this]{controller_.submit({{ModeProtocol::Status}});});
    connect(&controller_,&GalvoController::stateChanged,query,[this,query] {
        query->setEnabled(controller_.isOpen() && !controller_.isBusy());
    });
    connect(stopTracking_,&QPushButton::clicked,this,[this]{
        controller_.submit({{ModeProtocol::Run,QByteArray(1,0)}});
    });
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
    toolbar->setContentsMargins(6, 10, 6, 10);
    toolbar->setSpacing(4);
    pointCount_ = new ElaText(panel);
    pointCount_->setTextPixelSize(14);
    pointCount_->setWordWrap(false);
    estimatedFps_ = new ElaText(panel);
    estimatedFps_->setTextPixelSize(14);
    estimatedFps_->setWordWrap(false);
    updatePreviewMetrics();

    auto* original = new ElaPushButton(QStringLiteral("原图"), panel);
    original->setFixedSize(62, 32);
    original->setEnabled(false);
    scanPathButton_ = new ElaPushButton(QStringLiteral("扫描轨迹"), panel);
    scanPathButton_->setFixedSize(96, 32);
    scanPathButton_->setToolTip(QStringLiteral("用 1 秒动画预览扫描顺序，点击可重新播放"));
    scanPathButton_->setEnabled(false);

    auto* metrics = new QVBoxLayout;
    metrics->setSpacing(0);
    metrics->addWidget(pointCount_);
    metrics->addWidget(estimatedFps_);
    toolbar->addLayout(metrics);
    toolbar->addStretch();
    orientationToolbar_ = new ScanOrientationToolbar(panel);
    toolbar->addWidget(orientationToolbar_);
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
    auto* controlsScroll = new ElaScrollArea(this);
    controlsScroll->setAccessibleName(QStringLiteral("绘制控制面板"));
    controlsScroll->setFixedWidth(320);
    controlsScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    controlsScroll->setWidgetResizable(true);
    controlsScroll->setWidget(controls_);
    body->addWidget(controlsScroll);
    auto* drawing = new QWidget(this);
    body->setContentsMargins(0,0,0,0);
    drawing->setLayout(body);
    pages_ = new QStackedWidget(this);
    pages_->addWidget(new ElaText("待机模式",18,this));
    pages_->addWidget(drawing);
    pages_->addWidget(new ElaText("跟瞄模式 · 功能预留",18,this));
    pages_->addWidget(new TrackingPage(controller_,this));
    layout->addWidget(pages_,1);
    displayMode(ModeProtocol::Draw);
    connect(&controller_,&GalvoController::modeConfirmed,this,&DrawingPage::displayMode);

    connect(refresh_, &ElaToolButton::clicked, this, &DrawingPage::refreshPorts);
    connect(ports_, &ElaComboBox::currentIndexChanged, this, &DrawingPage::updateDeviceControls);
    connect(connectButton_, &ElaPushButton::clicked, this, [this] {
        if (controller_.isOpen()) {
            controller_.disconnectPort();
        } else {
            controller_.openPort(ports_->currentData().toString(), controls_->brightnessPercent(), pages_->currentIndex());
        }
    });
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
    connect(preview_, &TrajectoryPreview::targetChanged, this, [this](quint16 x, quint16 y) {
        manualPoint_ = {x, y};
    });
    connect(preview_, &TrajectoryPreview::positionRequested, this, [this](quint16 x, quint16 y) {
        if (controller_.isOpen() && !controller_.isStopping() && !controller_.isDisconnecting()) {
            manualPoint_ = {x, y};
            positionPending_ = true;
        }
    });
    cubePreviewTimer_.setSingleShot(true);
    cubePreviewTimer_.setTimerType(Qt::PreciseTimer);
    connect(&cubePreviewTimer_, &QTimer::timeout, this, &DrawingPage::updateCubePreview);
    const auto resetManual = [this] {
        cubePreviewTimer_.stop();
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
        if (mode == 4) generateTrajectory();
    });
    connect(&controller_, &GalvoController::disconnected, this, [this] {
        cubePreviewTimer_.stop();
        positionPending_ = brightnessPending_ = laserPending_ = false;
        desiredLaser_ = false;
        preview_->resetPosition();
    });
    auto* manualSender = new QTimer(this);
    manualSender->setInterval(10);
    connect(manualSender, &QTimer::timeout, this, [this] {
        if ((controls_->drawingMode() != 1 && controls_->drawingMode() != 5) || !controller_.isOpen() || controller_.isBusy()
            || !controller_.canDraw() || controller_.isStopping() || controller_.isDisconnecting()) return;
        if (laserPending_ && !desiredLaser_) {
            laserPending_ = false;
            controller_.setLaserEnabled(false);
        } else if (brightnessPending_) {
            brightnessPending_ = false;
            controller_.setBrightness(controls_->brightnessPercent());
        } else if (positionPending_) {
            positionPending_ = false;
            controller_.sendPosition(orientationToolbar_->orientation().map(manualPoint_));
        } else if (laserPending_) {
            laserPending_ = false;
            controller_.setLaserEnabled(desiredLaser_);
        }
    });
    manualSender->start();
    connect(orientationToolbar_, &ScanOrientationToolbar::orientationChanged, this, [this] {
        if (controls_->drawingMode() == 1 || controls_->drawingMode() == 5) {
            positionPending_ = true;
        }
    });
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
    const auto invalidateText = [this] {
        if (controls_->drawingMode() == 6) {
            points_.clear();
            updateTrajectoryPreview();
        }
    };
    connect(controls_, &DrawingControls::drawingTextChanged, this, invalidateText);
    connect(controls_, &DrawingControls::strokeOptionsChanged, this, [this] {
        points_.clear();
        updateTrajectoryPreview();
    });
    connect(controls_, &DrawingControls::scanRequested, this, [this] {
        const auto outputPoints = orientationToolbar_->orientation().map(points_);
        if (pathCount_ > 1) {
            controller_.sendGatedScan(outputPoints, controls_->onDelay(), controls_->offDelay());
        } else {
            controller_.sendScan(outputPoints);
            if (controls_->drawingMode() == 4 && !outputPoints.isEmpty()) {
                startCubePreview();
            }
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
        if (controls_->drawingMode() == 4) {
            generateTrajectory();
            return;
        }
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
    const int mode = controls_->drawingMode();
    pathCount_ = 0;
    QString error;
    if (mode == 0) {
        points_ = GalvoProtocol::shape(controls_->patternIndex(), count, controls_->amplitudePercent());
    } else if (mode == 4) {
        auto loop = CubeTrajectory::rotatingCube(controls_->amplitudePercent(), controls_->targetFps(),
                                                controls_->rotationRpm());
        points_ = std::move(loop.points);
        cubePoseCount_ = loop.poseCount;
        startCubePreview();
    } else if (mode == 2 || mode == 6) {
        HandDrawTrajectory trajectory;
        if (mode == 2) {
            trajectory = preview_->strokeTrajectory(count, controls_->amplitudePercent(),
                                                    controls_->closedStroke(),
                                                    controls_->startHold(), controls_->endHold());
        } else {
            const auto text = buildTextPaths(controls_->drawingText(), controls_->textStyle(),
                                             controls_->textSpacing());
            error = text.error;
            if (error.isEmpty()) {
                trajectory = buildHandDrawTrajectory(text.strokes, count, controls_->amplitudePercent(),
                                                     false, controls_->startHold(), controls_->endHold(), true);
            }
        }
        points_ = std::move(trajectory.points);
        pathCount_ = trajectory.pathCount;
    } else {
        return;
    }
    const bool overPointLimit = points_.isEmpty() && pathCount_ > 0;
    updateTrajectoryPreview();
    if (!error.isEmpty()) {
        controls_->setStrokeStatus(error);
    } else if (overPointLimit) {
        controls_->setStrokeStatus(mode == 6
            ? QStringLiteral("点数超过上限，请缩短文字或减少首尾保持")
            : QStringLiteral("点数超过上限，请减少首尾保持或简化图案"));
    }
}

void DrawingPage::startCubePreview()
{
    displayedCubePose_ = -1;
    cubePreviewClock_.start();
    updateCubePreview();
}

void DrawingPage::updateCubePreview()
{
    if (controls_->drawingMode() != 4 || points_.isEmpty()) {
        cubePreviewTimer_.stop();
        return;
    }
    constexpr qint64 NanosecondsPerPoint = 1'000'000'000 / GalvoProtocol::PointsPerSecond;
    constexpr qint64 NanosecondsPerMillisecond = 1'000'000;
    const int pointCount = int(points_.size());
    const qint64 duration = pointCount * NanosecondsPerPoint;
    const qint64 phase = cubePreviewClock_.nsecsElapsed() % duration;
    const qint64 sample = phase / NanosecondsPerPoint;
    // Invert poseStart's integer division so pose boundaries match the wire data.
    const int pose = int(((sample + 1) * cubePoseCount_ - 1) / pointCount);
    const int nextPose = CubeTrajectory::poseStart(pose + 1, cubePoseCount_, pointCount);
    if (cubePoseCount_ > 1) {
        const qint64 remaining = nextPose * NanosecondsPerPoint - phase;
        cubePreviewTimer_.start(int((remaining + NanosecondsPerMillisecond - 1)
                                    / NanosecondsPerMillisecond));
    } else {
        cubePreviewTimer_.stop();
    }
    if (displayedCubePose_ == pose) {
        return;
    }

    displayedCubePose_ = pose;
    const int first = CubeTrajectory::poseStart(pose, cubePoseCount_, pointCount);
    preview_->setPoints(points_.sliced(first, nextPose - first), true);
}

void DrawingPage::updatePreviewMetrics()
{
    if (controls_->drawingMode() == 4) {
        pointCount_->setText(QStringLiteral("循环点数  %1").arg(points_.size()));
        const double fps = points_.isEmpty() ? 0
            : double(GalvoProtocol::PointsPerSecond) * cubePoseCount_ / points_.size();
        estimatedFps_->setText(QStringLiteral("估算动画  %1 FPS").arg(fps, 0, 'f', 1));
        estimatedFps_->setToolTip(QString());
        return;
    }
    const auto count = !points_.isEmpty() ? points_.size() : GalvoProtocol::pointsForFps(controls_->targetFps());
    const double fps = double(GalvoProtocol::PointsPerSecond) / count;
    pointCount_->setText(QStringLiteral("每帧点数  %1").arg(count));
    const bool gated = !points_.isEmpty() && pathCount_ > 1;
    estimatedFps_->setText((gated ? QStringLiteral("基准帧率  %1 FPS")
                                 : QStringLiteral("预计帧率  %1 FPS")).arg(fps, 0, 'f', 1));
    estimatedFps_->setToolTip(gated ? QStringLiteral("未计入逐点出光等待，实际帧率会更低") : QString());
}

void DrawingPage::updateTrajectoryPreview()
{
    const int mode = controls_->drawingMode();
    const bool generated = !points_.isEmpty();
    if (!generated) {
        pathCount_ = 0;
    }
    const bool gated = pathCount_ > 1;
    if (gated) {
        preview_->setGatedPoints(points_);
    } else if (mode != 4 || !generated) {
        preview_->setPoints(points_);
    }
    if (mode == 2 || mode == 6) {
        controls_->setStrokeDelaysEnabled(!generated || gated);
        const auto protocol = gated ? QStringLiteral("逐点出光") : QStringLiteral("原坐标协议");
        if (mode == 2) {
            controls_->setStrokeStatus(generated
                ? QStringLiteral("%1 笔 → %2 条连续路径 · %3")
                    .arg(preview_->strokeCount()).arg(pathCount_).arg(protocol)
                : QStringLiteral("%1 笔 · 点击生成轨迹").arg(preview_->strokeCount()));
        } else if (generated) {
            const int budget = GalvoProtocol::pointsForFps(controls_->targetFps());
            auto status = QStringLiteral("%1 条路径 · %2").arg(pathCount_).arg(protocol);
            if (points_.size() > budget) {
                status += QStringLiteral(" · 字形点数超过目标帧率预算");
            }
            controls_->setStrokeStatus(status);
        } else {
            controls_->setStrokeStatus(QString());
        }
    }
    updatePreviewMetrics();
    scanPathButton_->setEnabled(mode != 4 && points_.size() > 1);
    updateDeviceControls();
}

void DrawingPage::updateDeviceControls()
{
    const bool connected = controller_.isOpen();
    const bool disconnecting = controller_.isDisconnecting();
    orientationToolbar_->setEnabled(!disconnecting && !controller_.isStopping());
    ports_->setEnabled(!connected && ports_->count() > 1);
    refresh_->setEnabled(!connected);
    connectButton_->setText(connected ? QStringLiteral("断开") : QStringLiteral("连接"));
    connectButton_->setEnabled(!disconnecting && (connected || ports_->currentData().isValid()));
    stopTracking_->setEnabled(connected && controller_.feedback().mode == ModeProtocol::Track && !controller_.isBusy());
    stop_->setEnabled(connected && controller_.canDraw() && !controller_.isStopping());
    const bool manual = controls_->drawingMode() == 1 || controls_->drawingMode() == 5;
    controls_->setDeviceState(connected && controller_.canDraw(), manual ? controller_.isStopping() || disconnecting : controller_.isBusy(),
                             manual ? desiredLaser_ : controller_.isLaserEnabled(), !manual && !points_.isEmpty());
}

void DrawingPage::requestMode(int mode)
{
    if (!controller_.isOpen()) displayMode(mode);
    else controller_.submit({{ModeProtocol::Switch,QByteArray(1,char(mode))}});
}

void DrawingPage::displayMode(int mode)
{
    if (mode<ModeProtocol::Idle || mode>ModeProtocol::Track) return;
    if (mode != ModeProtocol::Draw) {
        cubePreviewTimer_.stop();
        positionPending_ = brightnessPending_ = laserPending_ = desiredLaser_ = false;
    }
    const QStringList names{"待机模式","画图模式","跟瞄模式","跟踪模式"};
    modeTitle_->setText(names.value(mode));
    pages_->setCurrentIndex(mode);
    stop_->setVisible(mode == ModeProtocol::Draw);
    stopTracking_->setVisible(mode == ModeProtocol::Track);
}
