#include "checkerswidget.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    checkersWidget w;
    w.show();
    return QCoreApplication::exec();
}
