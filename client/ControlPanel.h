#ifndef CONTROLPANEL_H
#define CONTROLPANEL_H
#include "qcustomplot.h"
#include <QListWidget>
#include <QMainWindow>
#include <QListWidgetItem>
#include <QTcpSocket>
#include <QTcpServer>
#include <vector>
#include <QVector>



using namespace std;

QT_BEGIN_NAMESPACE
namespace Ui {
class ControlPanel;
}
QT_END_NAMESPACE

class Points
{
private:
    vector<double> flowRate;
    vector<double> concentration;
    vector<double> level;

public:
    void addPoint_flowRate(double NflowRate);
    void addPoint_concentration(double Nconcentration);
    void addPoint_level(double Nlevel);
    void addPoint(double NflowRate, double Nconcentration, double Nlevel);
    void clear();
    void removePoint(size_t index);
    bool isEmpty() const { return flowRate.empty(); }
    size_t size() const { return flowRate.empty() ? 0 : flowRate.size(); }
    void updatePoint(size_t index, double newFlowRate, double newConcentration, double newLevel);

    //retepbl
    const vector<double>& getFlowRate() const { return flowRate; }
    const vector<double>& getConcentration() const { return concentration; }
    const vector<double>& getLevel() const { return level; }
};

class ControlPanel : public QMainWindow
{
    Q_OBJECT

public:
    ControlPanel(QWidget *parent = nullptr);
    ~ControlPanel();

private:
    // переменные для коэффициентов
    double m_a_conc, m_b_conc, m_a_level, m_b_level;
    QListWidget* lastActiveList = nullptr;
    Points concentrationPoints;
    Points levelPoints;
    double currentFlowRate;

    Ui::ControlPanel *ui;
    QTcpSocket* socket;
    QByteArray Data;
    void SendToServer(QString str);

private:
    void setupPlot();  // настройка графика
    void plotPoints(); // отрисовка точек
    void plotRegressionLines(double a_conc, double b_conc, double a_level, double b_level);
    void clearPlot();  // очистка графика
    bool saveAllData(const QString& baseFileName);
    bool savePoints(const QString& fileName);      // точки
    bool saveCoefficients(const QString& fileName); // коэффициенты
    bool saveGraphImage(const QString& fileName);   // график
    bool loadPointsForCalculation(const QString& fileName);
    bool showConnectionDialog(QString* address, int* port);
private slots:
    void sendPointsToServer();
    void on_deleteButton_clicked();
    void on_actionConnect_triggered();
    void slotReadyRead();
    void slotDisconnected();
    void slotError(QAbstractSocket::SocketError error);
    void on_actionInformation_about_program_triggered();
    void on_actionInformation_about_student_triggered();
    void on_add_data_Button_clicked();
    void on_pushButton_Delete_All_clicked();
    //void on_tableWidget_cellActivated(int row, int column);
    void editSelectedPoint(QListWidgetItem * /*item*/);
    //void on_pushButton_clicked();
    void on_createagraphButton_clicked();

    void on_actionSave_data_triggered();

    void on_actionUpload_data_triggered();

signals:
    void dataReceived(const QVector<double>& concentrationCoeffs,
                      const QVector<double>& levelCoeffs);

};

/// ГРАФИКИ!!!!!!!!!!!!




#endif // CONTROLPANEL_H
