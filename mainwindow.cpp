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
    setWindowTitle("LBGD");
    resize(1280, 800);
    setMinimumSize(900, 600);
    setUserInfoCardVisible(false);
    setIsAllowPageOpenInNewWindow(false);
    setNavigationBarWidth(200);

    addPageNode(QStringLiteral("工作台"),
        createPage(QStringLiteral("工作台"), QStringLiteral("工作区已就绪，后续在这里接入可拖拽组件。")), ElaIconType::House);
    addPageNode(QStringLiteral("连接管理"),
        createPage(QStringLiteral("连接管理"), QStringLiteral("后续配置 TCP、UDP、串口和 Modbus 连接。当前尚未连接任何设备。")), ElaIconType::Link);
    auto* settings = createPage(QStringLiteral("设置"), QStringLiteral("界面主题"));
    auto* themeButton = new ElaPushButton(QStringLiteral("切换深色 / 浅色主题"), settings);
    themeButton->setFixedWidth(220);
    static_cast<QVBoxLayout*>(settings->layout())->insertWidget(2, themeButton);
    connect(themeButton, &ElaPushButton::clicked, this, [] {
        eTheme->setThemeMode(eTheme->getThemeMode() == ElaThemeType::Dark
            ? ElaThemeType::Light : ElaThemeType::Dark);
    });
    addPageNode(QStringLiteral("设置"), settings, ElaIconType::GearComplex);

    auto* bar = new ElaStatusBar(this);
    bar->addWidget(new ElaText(QStringLiteral("就绪 · 未连接设备"), 13, bar));
    setStatusBar(bar);
    moveToCenter();
}
