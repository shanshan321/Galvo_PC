#include "mainwindow.h"

#include <QApplication>
#include <QIcon>
#include "ElaApplication.h"
#include "ElaTheme.h"

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    QCoreApplication::setOrganizationName("Galvo");
    QCoreApplication::setApplicationName("Galvo");
    a.setWindowIcon(QIcon(QStringLiteral(":/app/icon.png")));
    eApp->init();
    eTheme->setThemeMode(ElaThemeType::Dark);
    MainWindow w;
    w.show();
    return QApplication::exec();
}
