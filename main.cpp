#include "mainwindow.h"
#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    a.setApplicationName("Qt Chat System");
    a.setOrganizationName("OS Project");

    MainWindow w;
    w.show();

    return a.exec();
}
