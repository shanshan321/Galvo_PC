#ifndef GALVO_TITLEBARMENUS_H
#define GALVO_TITLEBARMENUS_H

#include <QWidget>

class TitleBarMenus : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBarMenus(QWidget* parent = nullptr);

Q_SIGNALS:
    void modeRequested(int mode);
};

#endif // GALVO_TITLEBARMENUS_H
