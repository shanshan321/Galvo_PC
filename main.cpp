#include "mainwindow.h"

#include <QApplication>
#include "ElaApplication.h"
#include "ElaTheme.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("LBGD");
    QCoreApplication::setApplicationName("LBGD");
    eApp->init();
    eTheme->setThemeMode(ElaThemeType::Dark);
    MainWindow w;
    w.show();
    return QApplication::exec();
}
