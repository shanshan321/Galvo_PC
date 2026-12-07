#include "mainwindow.h"
#include <QVBoxLayout>
#include "ElaPushButton.h"
#include "ElaStatusBar.h"
#include "ElaText.h"
#include "ElaTheme.h"

namespace {
QWidget* createPage(const QString& title, const QString& description)
{
    auto* page = new QWidget;
    page->setWindowTitle(title);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(32, 28, 32, 28);
    layout->setSpacing(16);
    auto* heading = new ElaText(title, 26, page);
    heading->setIsBold(true);
    auto* detail = new ElaText(description, 15, page);
    detail->setWordWrap(true);
    layout->addWidget(heading);
    layout->addWidget(detail);
    layout->addStretch();
    return page;
}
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

    auto* bar = new ElaStatusBar(this);
    bar->addWidget(new ElaText(QStringLiteral("就绪 · 未连接设备"), 13, bar));
    setStatusBar(bar);
    moveToCenter();
}
