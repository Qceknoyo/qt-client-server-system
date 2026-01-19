#include "server.h"
#include <QTcpSocket>
#include <QDataStream>
#include <QFile>
#include <windows.h> // for dll
#include <QDebug>

typedef int (*CalculateFunc)(const double*, const double*, int, double*, double*, double*, double*); // объявление тип функции из dll

Server::Server()
{
    QFile file("../config/config.txt");

    if (!file.open(QIODevice::ReadOnly)) {
        qDebug() << "Ошибка открытия файла!";
        return;
    }

    QTextStream out(&file);

    QHostAddress adress(out.readLine());
    int host = out.readLine().toInt();

    if(this->listen(adress, host))
    {
        qDebug() << "Server started on port " << host;
    }
    else
    {
        qDebug() << "Server failed to start";
    }
}

bool Server::calculateWithDLL(const QVector<double>& flowRate,
                              const QVector<double>& concentration,
                              const QVector<double>& level,
                              double* a_conc, double* b_conc,
                              double* a_level, double* b_level)
{
    // попытка загрузить dll
    HMODULE hDLL = LoadLibraryA("mylib.dll");
    if (!hDLL) {
        qDebug() << "Ошибка загрузки DLL: mylib.dll не найден";
        return false;
    }

    // Обновленный тип функции - теперь 3 массива!
    typedef int (*CalculateFunc3)(const double*, const double*, const double*,
                                  int, double*, double*, double*, double*);

    // Получаем указатель на новую функцию
    CalculateFunc3 func = (CalculateFunc3)(void*)GetProcAddress(hDLL, "calculateAllCoefficients");
    if (!func) {
        qDebug() << "Функция calculateAllCoefficients не найдена в DLL";
        FreeLibrary(hDLL);
        return false;
    }

    qDebug() << "Вызов DLL с параметрами:";
    if (flowRate.size() >= 2) {
        qDebug() << "  Расход[0] =" << flowRate[0] << "Расход[1] =" << flowRate[1];
    }
    if (concentration.size() >= 2) {
        qDebug() << "  Конц[0] =" << concentration[0] << "Конц[1] =" << concentration[1];
    }
    if (level.size() >= 2) {
        qDebug() << "  Уров[0] =" << level[0] << "Уров[1] =" << level[1];
    }

    // Вызываем новую функцию DLL с тремя массивами
    int result = func(flowRate.constData(),
                      concentration.constData(),
                      level.constData(),
                      flowRate.size(),
                      a_conc, b_conc,
                      a_level, b_level);

    FreeLibrary(hDLL);

    if (result == 1) {
        qDebug() << "DLL расчет успешен";
        qDebug() << "  Концентрация: y =" << *a_conc << "+" << *b_conc << "*x";
        qDebug() << "  Уровень: y =" << *a_level << "+" << *b_level << "*x";
        return true;
    } else {
        qDebug() << "Ошибка в расчете DLL (вернула 0)";
        return false;
    }
}

// старая функция если не будет из dll вычисляться
void Server::calculateInternal(const QVector<double>& flowRate,
                               const QVector<double>& concentration,
                               const QVector<double>& level,
                               double* a_conc, double* b_conc,
                               double* a_level, double* b_level)
{
    int n = flowRate.size();

    // РЕГРЕССИЯ КОНЦЕНТРАЦИИ ОТ РАСХОДА
    double sumX = 0, sumY = 0, sumXY = 0, sumX2 = 0;
    for(int i = 0; i < n; ++i) {
        double x = flowRate[i];      //  расход
        double y = concentration[i]; // концентрация
        sumX += x;
        sumY += y;
        sumXY += x * y;
        sumX2 += x * x;
    }

    double denominator = n * sumX2 - sumX * sumX;
    if(fabs(denominator) < 1e-10) {
        *a_conc = 0;
        *b_conc = 0;
    } else {
        *b_conc = (n * sumXY - sumX * sumY) / denominator; // коэффициент наклона
        *a_conc = (sumY - (*b_conc) * sumX) / n;           // свободный член
    }

    // РЕГРЕССИЯ УРОВНЯ ОТ РАСХОДА
    sumX = sumY = sumXY = sumX2 = 0;
    for(int i = 0; i < n; ++i) {
        double x = flowRate[i];   //  расход
        double y = level[i];      // уровень
        sumX += x;
        sumY += y;
        sumXY += x * y;
        sumX2 += x * x;
    }

    denominator = n * sumX2 - sumX * sumX;
    if(fabs(denominator) < 1e-10) {
        *a_level = 0;
        *b_level = 0;
    } else {
        *b_level = (n * sumXY - sumX * sumY) / denominator; // коэффициент наклона
        *a_level = (sumY - (*b_level) * sumX) / n;          // свободный член
    }

    qDebug() << "Internal calculation complete:";
    qDebug() << "  Concentration: y =" << *a_conc << "+" << *b_conc << "* x";
    qDebug() << "  Level: y =" << *a_level << "+" << *b_level << "* x";
    qDebug() << "  where x = flow rate (kg/s)";
}

void Server::slotReadyRead()
{
    QTcpSocket* clientSocket = qobject_cast<QTcpSocket*>(sender());
    if(!clientSocket) return;

    QDataStream in(clientSocket);
    in.setVersion(QDataStream::Qt_DefaultCompiledVersion);

    in.resetStatus();

    qDebug() << "Reading data from client...";
    qDebug() << "Bytes available:" << clientSocket->bytesAvailable();

    // размер Расхода
    qint32 sizeFlow;
    in >> sizeFlow;
    qDebug() << "Size Flow:" << sizeFlow;

    if(sizeFlow <= 0 || sizeFlow > 10000)
    {
        qDebug() << "Invalid sizeFlow:" << sizeFlow;
        clientSocket->readAll();
        return;
    }

    // читаем вектор РАСХОДА
    QVector<double> flowRate;
    flowRate.resize(sizeFlow);
    for(int i = 0; i < sizeFlow; i++)
    {
        in >> flowRate[i];
    }

    // размер Концетрации
    qint32 sizeConc;
    in >> sizeConc;
    qDebug() << "Size Concentration:" << sizeConc;

    if(sizeConc <= 0 || sizeConc > 10000)
    {
        qDebug() << "Invalid sizeConc:" << sizeConc;
        clientSocket->readAll();
        return;
    }

    // читаем вектор концетрации
    QVector<double> concentration;
    concentration.resize(sizeConc);
    for(int i = 0; i < sizeConc; i++)
    {
        in >> concentration[i];
    }

    // размер уровня
    qint32 sizeLevel;
    in >> sizeLevel;
    qDebug() << "Size Level:" << sizeLevel;

    if(sizeLevel <= 0 || sizeLevel > 10000)
    {
        qDebug() << "Invalid sizeLevel:" << sizeLevel;
        clientSocket->readAll();
        return;
    }

    // читаем вектор УРОВНЯ
    QVector<double> level;
    level.resize(sizeLevel);
    for(int i = 0; i < sizeLevel; i++)
    {
        in >> level[i];
    }

    qDebug() << "Received" << sizeConc << "concentration points and" << sizeLevel << "level points";

    // проверка на равность размера
    if(sizeFlow != sizeConc || sizeFlow != sizeLevel)
    {
        qDebug() << "ERROR: Vectors have different sizes!"
                 << sizeFlow << "!=" << sizeConc << "!=" << sizeLevel;
        return;
    }

    // доп. проверка на пустые векторы
    if(flowRate.size() >= 3 && concentration.size() >= 3 && level.size() >= 3)
    {
        qDebug() << "First 3 Flow values:" << flowRate[0] << flowRate[1] << flowRate[2];
        qDebug() << "First 3 Concentration values:" << concentration[0] << concentration[1] << concentration[2];
        qDebug() << "First 3 Level values:" << level[0] << level[1] << level[2];
    }
    else
    {
        qDebug() << "Vectors too small for sample output";
    }

    // вычисляем коэффициенты
    calculateAndSendCoefficients(clientSocket, flowRate, concentration, level);
}

void Server::calculateAndSendCoefficients(QTcpSocket* clientSocket,
                                          const QVector<double>& flowRate,
                                          const QVector<double>& concentration,
                                          const QVector<double>& level)
{
    if(flowRate.isEmpty() || concentration.isEmpty() || level.isEmpty() ||
        flowRate.size() != concentration.size() || flowRate.size() != level.size())
    {
        qDebug() << "ERROR: Invalid vectors for calculation";
        return;
    }

    double a_conc, b_conc, a_level, b_level;

    // пробуем использовать dll
    if (calculateWithDLL(flowRate, concentration, level, &a_conc, &b_conc, &a_level, &b_level)) {
        qDebug() << "Using DLL for calculation";
    }
    // если dll'ка не сработала
    else {
        qDebug() << "Using internal calculation";
        calculateInternal(flowRate, concentration, level, &a_conc, &b_conc, &a_level, &b_level);
    }

    qDebug() << "Calculated coefficients:";
    qDebug() << "a_conc:" << a_conc << "b_conc:" << b_conc;
    qDebug() << "a_level:" << a_level << "b_level:" << b_level;

    // отправляем коэффициенты клиенту
    SentToClient(clientSocket, a_conc, b_conc, a_level, b_level);
}


void Server::slotDisconnected()
{
    QTcpSocket* socket = qobject_cast<QTcpSocket*>(sender());
    if(!socket)
        return;

    Sockets.removeOne(socket);
    qDebug() << "Client disconnected" << socket->socketDescriptor()
             << "Remaining clients:" << Sockets.size();

    socket->deleteLater();
}

void Server::SentToClient(QTcpSocket* clientSocket,
                          double a_conc, double b_conc,
                          double a_level, double b_level)
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_DefaultCompiledVersion);

    out << a_conc << b_conc << a_level << b_level;

    clientSocket->write(data);
    qDebug() << "Sent coefficients to client";
}

void Server::SentToAllClients(QString str)
{
    QByteArray data;
    QDataStream out(&data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_DefaultCompiledVersion);
    out << str;

    for(QTcpSocket* socket : Sockets)
    {
        if(socket->state() == QAbstractSocket::ConnectedState)
        {
            socket->write(data);
        }
    }
}


//ф-ия для встречи и обработки пользователя
void Server::incomingConnection(qintptr socketDescriptor)
{
    QTcpSocket* socket = new QTcpSocket(this);
    if(!socket->setSocketDescriptor(socketDescriptor))
    {
        qDebug() << "Socket error:" << socket->errorString();
        delete socket;
        return;
    }

    connect(socket, &QTcpSocket::readyRead, this, &Server::slotReadyRead);
    connect(socket, &QTcpSocket::disconnected, this, &Server::slotDisconnected);

    Sockets.push_back(socket);
    qDebug() << "Client connected" << socketDescriptor;
}
