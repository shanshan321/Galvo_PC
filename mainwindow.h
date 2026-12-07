#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "ElaWindow.h"

class MainWindow : public ElaWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override = default;
};
#endif // MAINWINDOW_H
