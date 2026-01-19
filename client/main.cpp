#include "ControlPanel.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    ControlPanel w;
    w.setWindowTitle("Monitoring liquid mixing\\Мониторинг смешения жидкостей");
    w.show();
    return a.exec();
}
