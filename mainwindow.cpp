#include "mainwindow.h"
#include "ui/drawing/drawingpage.h"

#include "ElaStatusBar.h"
#include "ElaText.h"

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
    setCurrentStackIndex(1);

    auto* bar = new ElaStatusBar(this);
    bar->addWidget(new ElaText(QStringLiteral("就绪 · 未连接设备"), 13, bar));
    setStatusBar(bar);
    moveToCenter();
}
