#include "server.h"
#include <QCoreApplication>
#include <QTcpServer>
#include <QTcpSocket>
#include <QDebug>


int main(int argc, char *argv[])
{
    QCoreApplication a(argc, argv);
    Server s;
    return a.exec();
}
