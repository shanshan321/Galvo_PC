#include "mainwindow.h"
#include "ui/drawing/drawingpage.h"
#include "ui/shell/titlebarmenus.h"

#include "ElaStatusBar.h"
#include "ElaText.h"

namespace {
constexpr int DrawingPageIndex = 1;
}

MainWindow::MainWindow(QWidget *parent)
    : ElaWindow(parent)
{
    setWindowTitle("振镜控制系统");
    resize(1280, 800);
    setMinimumSize(900, 600);
    setWindowButtonFlag(ElaAppBarType::RouteBackButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::RouteForwardButtonHint, false);
    setWindowButtonFlag(ElaAppBarType::NavigationButtonHint, false);
    setUserInfoCardVisible(false);
    setIsAllowPageOpenInNewWindow(false);
    setNavigationBarWidth(200);
    setNavigationBarDisplayMode(ElaNavigationType::Minimal);

    setStackSwitchMode(ElaWindowType::None);
    addCentralWidget(new DrawingPage(this));
    setCurrentStackIndex(DrawingPageIndex);

    auto* titleBarMenus = new TitleBarMenus(this);
    connect(titleBarMenus, &TitleBarMenus::drawingModeRequested, this, [this] {
        setCurrentStackIndex(DrawingPageIndex);
    });
    setCustomWidget(ElaAppBarType::MiddleArea, titleBarMenus);

    auto* bar = new ElaStatusBar(this);
    bar->addWidget(new ElaText(QStringLiteral("就绪 · 未连接设备"), 13, bar));
    setStatusBar(bar);
    moveToCenter();
}
