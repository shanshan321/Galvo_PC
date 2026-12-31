#include "titlebarmenus.h"

#include "ElaMenu.h"
#include "ElaToolButton.h"

#include <QAction>
#include <QActionGroup>
#include <QHBoxLayout>

namespace {
ElaToolButton* makeMenuButton(const QString& label, ElaIconType::IconName icon, QWidget* parent)
{
    auto* button = new ElaToolButton(parent);
    button->setText(label);
    button->setAccessibleName(label);
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setElaIcon(icon);
    button->setIconSize(QSize(20, 20));
    button->setFixedHeight(28);
    button->setFocusPolicy(Qt::StrongFocus);
    return button;
}
}

TitleBarMenus::TitleBarMenus(QWidget* parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(6);

    auto* modeButton = makeMenuButton(QStringLiteral("模式切换"), ElaIconType::LayerGroup, this);
    auto* modeMenu = new ElaMenu(modeButton);
    const QStringList names{"待机模式","画图模式","跟瞄模式","跟踪模式"};
    for (int mode : {1,2,3,0}) {
        auto* action = modeMenu->addAction(names[mode]);
        connect(action,&QAction::triggered,this,[this,mode]{ emit modeRequested(mode); });
    }
    modeButton->setMenu(modeMenu);

    auto* deviceButton = makeMenuButton(QStringLiteral("设备设置"), ElaIconType::Gear, this);
    auto* deviceMenu = new ElaMenu(deviceButton);
    deviceMenu->addElaIconAction(ElaIconType::Plug, QStringLiteral("串口设置"))->setEnabled(false);
    deviceMenu->addElaIconAction(ElaIconType::Sliders, QStringLiteral("激光设置"))->setEnabled(false);
    deviceButton->setMenu(deviceMenu);

    layout->addWidget(modeButton);
    layout->addWidget(deviceButton);
}
