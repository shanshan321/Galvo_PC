#include "drawingpage.h"
#include "drawingcontrols.h"
#include "trajectorypreview.h"

#include "ElaComboBox.h"
#include "ElaMenu.h"
#include "ElaPushButton.h"
#include "ElaText.h"
#include "ElaTheme.h"
#include "ElaToolButton.h"

#include <QAction>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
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

QWidget* createToolbar(QWidget* parent)
{
    auto* toolbar = new QWidget(parent);
    auto* layout = new QHBoxLayout(toolbar);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    auto* title = new ElaText(QStringLiteral("画图模式"), 16, toolbar);
    title->setIsBold(true);
    auto* ports = new ElaComboBox(toolbar);
    ports->addItem(QStringLiteral("选择 COM 口"));
    ports->setAccessibleName(QStringLiteral("串口"));
    ports->setFixedSize(150, 34);
    ports->setEnabled(false);
    auto* refresh = makeToolButton(ElaIconType::ArrowRotateRight, QStringLiteral("刷新串口"), toolbar);
    refresh->setEnabled(false);
    auto* connect = new ElaPushButton(QStringLiteral("连接"), toolbar);
    connect->setFixedSize(80, 34);
    connect->setEnabled(false);

    auto* stop = new QPushButton(QStringLiteral("停止扫描"), toolbar);
    stop->setObjectName(QStringLiteral("drawingStop"));
    stop->setFixedSize(100, 34);
    stop->setEnabled(false);
    auto* settings = makeToolButton(ElaIconType::GearComplex, QStringLiteral("设置"), toolbar);
    auto* menu = new ElaMenu(settings);
    auto* themeAction = menu->addAction(QStringLiteral("切换深色 / 浅色主题"));
    QObject::connect(themeAction, &QAction::triggered, menu, [] {
        const auto theme = eTheme->getThemeMode();
        eTheme->setThemeMode(theme == ElaThemeType::Dark ? ElaThemeType::Light : ElaThemeType::Dark);
    });
    settings->setMenu(menu);

    layout->addWidget(title);
    layout->addSpacing(10);
    layout->addWidget(ports);
    layout->addWidget(refresh);
    layout->addWidget(connect);
    layout->addStretch();
    layout->addWidget(stop);
    layout->addWidget(settings);
    return toolbar;
}

QFrame* createPreviewPanel(QWidget* parent)
{
    auto* panel = new QFrame(parent);
    panel->setObjectName(QStringLiteral("drawingPanel"));
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    auto* toolbar = new QHBoxLayout;
    toolbar->setContentsMargins(12, 10, 12, 10);
    toolbar->setSpacing(8);
    auto* importImage = new ElaPushButton(QStringLiteral("导入图片"), panel);
    importImage->setFixedSize(104, 32);
    importImage->setEnabled(false);
    auto* pattern = new ElaComboBox(panel);
    pattern->addItem(QStringLiteral("小圆"));
    pattern->setAccessibleName(QStringLiteral("测试图形"));
    pattern->setFixedSize(106, 32);

    auto* original = new ElaPushButton(QStringLiteral("原图"), panel);
    original->setFixedSize(62, 32);
    original->setCheckable(true);
    original->setEnabled(false);
    auto* trajectory = new ElaPushButton(QStringLiteral("扫描轨迹"), panel);
    trajectory->setFixedSize(96, 32);
    trajectory->setCheckable(true);
    trajectory->setChecked(true);
    trajectory->setDarkDefaultColor(QColor("#234A6F"));
    trajectory->setDarkHoverColor(QColor("#234A6F"));
    trajectory->setLightDefaultColor(QColor("#D9EBFF"));
    trajectory->setLightHoverColor(QColor("#D9EBFF"));
    auto* views = new QButtonGroup(panel);
    views->addButton(original);
    views->addButton(trajectory);

    toolbar->addWidget(importImage);
    toolbar->addWidget(pattern);
    toolbar->addStretch();
    toolbar->addWidget(original);
    toolbar->addWidget(trajectory);
    layout->addLayout(toolbar);

    auto* divider = new QFrame(panel);
    divider->setObjectName(QStringLiteral("drawingDivider"));
    divider->setFixedHeight(1);
    layout->addWidget(divider);
    layout->addWidget(new TrajectoryPreview(panel), 1);
    return panel;
}

void applyTheme(QWidget* page, ElaThemeType::ThemeMode theme)
{
    const bool dark = theme == ElaThemeType::Dark;
    page->setStyleSheet(QStringLiteral(
        "QFrame#drawingPanel { background: %1; border: 1px solid %2; border-radius: 7px; }"
        "QFrame#drawingDivider { background: %2; border: none; }"
        "QPushButton#drawingStop { background: %3; border: 1px solid %4; border-radius: 5px; color: %5; }"
        "QPushButton#drawingSend { background: %6; border: 1px solid %7; border-radius: 5px; color: %8; }"
    ).arg(dark ? QStringLiteral("#19232E") : QStringLiteral("#FFFFFF"),
          dark ? QStringLiteral("#2E3B4B") : QStringLiteral("#D7E1EA"),
          dark ? QStringLiteral("#2A2325") : QStringLiteral("#FFF2ED"),
          dark ? QStringLiteral("#785042") : QStringLiteral("#E8BBAA"),
          dark ? QStringLiteral("#DC9B83") : QStringLiteral("#9D4D35"),
          dark ? QStringLiteral("#183753") : QStringLiteral("#E8F2FF"),
          dark ? QStringLiteral("#2D587C") : QStringLiteral("#BAD6F3"),
          dark ? QStringLiteral("#9BC2E7") : QStringLiteral("#41698F")));
}
}

DrawingPage::DrawingPage(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(14, 10, 14, 8);
    layout->setSpacing(11);
    layout->addWidget(createToolbar(this));

    auto* body = new QHBoxLayout;
    body->setSpacing(10);
    body->addWidget(createPreviewPanel(this), 1);
    body->addWidget(new DrawingControls(this));
    layout->addLayout(body, 1);

    applyTheme(this, eTheme->getThemeMode());
    connect(eTheme, &ElaTheme::themeModeChanged, this, [this](ElaThemeType::ThemeMode theme) {
        applyTheme(this, theme);
    });
}
