#ifndef SERVER_H
#define SERVER_H
#include <QTcpServer>
#include <QTcpSocket>
#include <QVector>

class Server: public QTcpServer
{
    Q_OBJECT

public:
    Server();
    QTcpSocket *socket;

private:
    QVector <QTcpSocket*> Sockets;
    QByteArray Data; /// данные передаются именно QByteArray, можно и QDataStream, но если данные структурированные. можеть быть излишним для моей структуры
    //приватные методы для обработки бинарных данных
    void processBinaryData(QTcpSocket* socket, QDataStream& in);
    void calculateAndSendCoefficients(QTcpSocket* clientSocket,
                                      const QVector<double>& flowRate,
                                      const QVector<double>& concentration,
                                      const QVector<double>& level);
    bool calculateWithDLL(const QVector<double>& flowRate,
                             const QVector<double>& concentration,
                             const QVector<double>& level,
                             double* a_conc, double* b_conc,
                             double* a_level, double* b_level);
    void calculateInternal(const QVector<double>& flowRate, const QVector<double>& concentration, const QVector<double>& level, double* a_conc, double* b_conc,double* a_level, double* b_level);
public slots:
    void incomingConnection(qintptr socketDescriptor);
    void slotReadyRead();
    void slotDisconnected();

public slots:
    void SentToClient(QTcpSocket* clientSocket, double a_conc, double b_conc,double a_level, double b_level);
    void SentToAllClients(QString str);

};

#endif
