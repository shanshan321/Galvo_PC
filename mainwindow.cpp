#include "mainwindow.h"
#include "control/galvocontroller.h"
#include "ui/drawing/drawingpage.h"
#include "ui/shell/titlebarmenus.h"

#include "ElaStatusBar.h"
#include "ElaText.h"
#include "ElaTheme.h"

#include <QCloseEvent>
#include <QHBoxLayout>

namespace {
constexpr int DrawingPageIndex = 1;
}

MainWindow::MainWindow(QWidget *parent)
    : ElaWindow(parent), controller_(new GalvoController(this))
{
    setWindowTitle("振镜控制系统");
    resize(1280, 800);
    setMinimumSize(900, 600);
    setAppBarHeight(34);
    setIsDefaultClosed(false);
    connect(this, &ElaWindow::closeButtonClicked, this, &MainWindow::close);
    setWindowButtonFlag(ElaAppBarType::RouteBackButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::RouteForwardButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::NavigationButtonHint, false);
    setUserInfoCardVisible(false);
    setIsAllowPageOpenInNewWindow(false);
    setNavigationBarWidth(200);
    setNavigationBarDisplayMode(ElaNavigationType::Minimal);

    setStackSwitchMode(ElaWindowType::None);
    addCentralWidget(new DrawingPage(*controller_, this));
    setCurrentStackIndex(DrawingPageIndex);

    auto* titleBarMenus = new TitleBarMenus(this);
    connect(titleBarMenus, &TitleBarMenus::drawingModeRequested, this, [this] {
        setCurrentStackIndex(DrawingPageIndex);
    });
    setCustomWidget(ElaAppBarType::MiddleArea, titleBarMenus);

    auto* bar = new ElaStatusBar(this);
    bar->setSizeGripEnabled(false);
    bar->setContentsMargins(20, 0, 20, 0);
    auto* connectionGroup = new QWidget(bar);
    auto* connectionLayout = new QHBoxLayout(connectionGroup);
    connectionLayout->setContentsMargins(0, 0, 0, 0);
    connectionLayout->setSpacing(6);
    auto* connectionStatus = new ElaText(QStringLiteral("未连接设备"), 13, connectionGroup);
    connectionStatus->setWordWrap(false);
    auto* separator = new QWidget(connectionGroup);
    separator->setFixedSize(3, 16);
    const auto updateSeparatorColor = [separator] {
        separator->setStyleSheet(QStringLiteral("background-color: %1; border-radius: 1px;")
            .arg(ElaThemeColor(eTheme->getThemeMode(), PrimaryNormal).name()));
    };
    updateSeparatorColor();
    connect(eTheme, &ElaTheme::themeModeChanged, separator, updateSeparatorColor);
    connectionLayout->addWidget(connectionStatus);
    connectionLayout->addWidget(separator, 0, Qt::AlignVCenter);
    auto* operationStatus = new ElaText(bar);
    operationStatus->setTextPixelSize(13);
    operationStatus->setWordWrap(false);
    operationStatus->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    bar->addWidget(connectionGroup);
    bar->addPermanentWidget(operationStatus);
    setStatusBar(bar);
    connect(controller_, &GalvoController::stateChanged, connectionStatus, [this, connectionStatus] {
        connectionStatus->setText(controller_->isOpen()
            ? QStringLiteral("%1 · 已连接").arg(controller_->portName())
            : QStringLiteral("未连接设备"));
    });
    connect(controller_, &GalvoController::statusChanged, operationStatus, &ElaText::setText);
    connect(controller_, &GalvoController::disconnected, this, [this](bool stopSubmitted) {
        const bool closeNow = closePending_ && stopSubmitted;
        closePending_ = false;
        if (closeNow) {
            QTimer::singleShot(0, this, &MainWindow::close);
        }
    });
    moveToCenter();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (controller_->isOpen()) {
        event->ignore();
        closePending_ = true;
        controller_->disconnectPort();
        return;
    }
    ElaWindow::closeEvent(event);
}
