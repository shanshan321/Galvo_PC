#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ElaWindow.h"

class GalvoController;

class MainWindow : public ElaWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    GalvoController* controller_;
    bool closePending_ = false;
};
#endif // MAINWINDOW_H
