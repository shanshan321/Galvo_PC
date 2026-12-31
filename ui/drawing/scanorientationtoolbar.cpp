#include "scanorientationtoolbar.h"

#include "ElaText.h"
#include "ElaToolButton.h"

#include <QHBoxLayout>

ScanOrientationToolbar::ScanOrientationToolbar(QWidget* parent)
    : QWidget(parent)
{
    setAccessibleName(QStringLiteral("投影方向校正"));
    setFixedHeight(32);
    setToolTip(QStringLiteral("校正发送给振镜的方向，画布保持原样；先旋转，再按输出轴镜像，重新发送扫描后生效"));
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(2);
    const auto addButton = [this, layout](ElaIconType::IconName icon, const QString& name,
                                        const QString& actionName) {
        auto* button = new ElaToolButton(this);
        button->setProperty("orientationAction", actionName);
        button->setElaIcon(icon);
        button->setIconSize(QSize(16, 16));
        button->setFixedSize(28, 32);
        button->setAccessibleName(name);
        button->setToolTip(name + QStringLiteral("（校正实际投影方向）"));
        layout->addWidget(button);
        return button;
    };
    auto* horizontal = addButton(ElaIconType::ArrowsLeftRight, QStringLiteral("水平镜像"),
                                 QStringLiteral("mirrorHorizontal"));
    horizontal->setCheckable(true);
    connect(horizontal, &ElaToolButton::toggled, this, [this, horizontal](bool checked) {
        orientation_.mirrorHorizontal = checked;
        horizontal->setIsSelected(checked);
        horizontal->update();
        emit orientationChanged();
    });
    auto* vertical = addButton(ElaIconType::ArrowsUpDown, QStringLiteral("上下镜像"),
                               QStringLiteral("mirrorVertical"));
    vertical->setCheckable(true);
    connect(vertical, &ElaToolButton::toggled, this, [this, vertical](bool checked) {
        orientation_.mirrorVertical = checked;
        vertical->setIsSelected(checked);
        vertical->update();
        emit orientationChanged();
    });
    auto* left = addButton(ElaIconType::ArrowRotateLeft, QStringLiteral("向左旋转 90°"),
                           QStringLiteral("rotateLeft"));
    connect(left, &ElaToolButton::clicked, this, [this] { rotate(1); });
    rotationLabel_ = new ElaText(this);
    rotationLabel_->setTextPixelSize(12);
    rotationLabel_->setWordWrap(false);
    rotationLabel_->setFixedWidth(32);
    rotationLabel_->setAlignment(Qt::AlignCenter);
    rotationLabel_->setAccessibleName(QStringLiteral("输出旋转角度"));
    layout->addWidget(rotationLabel_);
    auto* right = addButton(ElaIconType::ArrowRotateRight, QStringLiteral("向右旋转 90°"),
                            QStringLiteral("rotateRight"));
    connect(right, &ElaToolButton::clicked, this, [this] { rotate(-1); });
    updateRotationLabel();
}

const ScanOrientation& ScanOrientationToolbar::orientation() const
{
    return orientation_;
}

void ScanOrientationToolbar::rotate(int quarterTurns)
{
    orientation_.quarterTurns = (orientation_.quarterTurns + quarterTurns + 4) % 4;
    updateRotationLabel();
    emit orientationChanged();
}

void ScanOrientationToolbar::updateRotationLabel()
{
    rotationLabel_->setText(QStringLiteral("%1°").arg(orientation_.quarterTurns * 90));
    rotationLabel_->setToolTip(QStringLiteral("当前输出逆时针旋转 %1°").arg(orientation_.quarterTurns * 90));
}
