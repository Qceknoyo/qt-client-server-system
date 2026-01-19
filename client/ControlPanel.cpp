#include "ControlPanel.h"
#include "ui_ControlPanel.h"
#include <QTcpSocket>
#include <QDataStream>
#include <QTextStream>
#include <QMessageBox>
#include <QDebug>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QMessageBox>
#include <iostream>

Points pts;

ControlPanel::ControlPanel(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::ControlPanel)
    , socket(nullptr)
{
    ui->setupUi(this);


    socket = new QTcpSocket(this);

    setupPlot();
    m_a_conc = m_b_conc = m_a_level = m_b_level = 0;

    //  подключать сигналы
    connect(socket, &QTcpSocket::readyRead,
            this, &ControlPanel::slotReadyRead);
    connect(socket, &QTcpSocket::disconnected,
            this, &ControlPanel::slotDisconnected);
    connect(socket, &QTcpSocket::errorOccurred,
            this, &ControlPanel::slotError);

    // клики для удаления
    connect(ui->listWidget_conc, &QListWidget::itemClicked,
            this, [this]() { lastActiveList = ui->listWidget_conc; });
    connect(ui->listWidget_level, &QListWidget::itemClicked,
            this, [this]() { lastActiveList = ui->listWidget_level; });

    // клики для изменения
    connect(ui->listWidget_conc, &QListWidget::itemDoubleClicked,
            this, &ControlPanel::editSelectedPoint);
    connect(ui->listWidget_level, &QListWidget::itemDoubleClicked,
            this, &ControlPanel::editSelectedPoint);

    // инициализация графика пока отправка (пока убрал какие то проблемы с графиком из-за двойной обратки и инициализации)
    //connect(ui->createagraphButton, &QPushButton::clicked,
    //        this, &ControlPanel::sendPointsToServer);

}

ControlPanel::~ControlPanel()
{
    delete ui;
    // socket удалится автоматически (родитель = this)
}

void ControlPanel::SendToServer(QString str)
{
    if(!socket || socket->state() != QAbstractSocket::ConnectedState)
    {
        ui->textBrowser->append("Не подключен к серверу!");
        return;
    }

    Data.clear();
    QDataStream out(&Data, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_DefaultCompiledVersion);
    out << str;

    socket->write(Data);
}

// void ControlPanel::slotReadyRead()
// {
//
//     // не нужно вызывать sender() у нас только один сокет=

//     QDataStream in(socket);
//     in.setVersion(QDataStream::Qt_DefaultCompiledVersion);

//     if(in.status() == QDataStream::Ok)
//     {
//         QString str;
//         in >> str;
//         ui->textBrowser->append("Сервер: " + str);
//     }
//     else
//     {
//         qDebug() << "Ошибка чтения данных";
//     }
// }


void ControlPanel::slotReadyRead()
{
    if (!socket) return;

    QDataStream in(socket);
    in.setVersion(QDataStream::Qt_DefaultCompiledVersion);

    // проверяем, что есть достаточно данных для 4 double (32 байта)
    if (socket->bytesAvailable() < static_cast<qint64>(4 * sizeof(double))) {
        qDebug() << "Ожидаем больше данных...";
        return;
    }

    // читаем коэффициенты
    double a_conc, b_conc, a_level, b_level;

    in >> a_conc >> b_conc >> a_level >> b_level;

    if (in.status() != QDataStream::Ok) {
        qDebug() << "Ошибка чтения коэффициентов";
        return;
    }

    qDebug() << "Получены коэффициенты:";
    qDebug() << "a_conc:" << a_conc << "b_conc:" << b_conc;
    qDebug() << "a_level:" << a_level << "b_level:" << b_level;

    m_a_conc = a_conc;
    m_b_conc = b_conc;
    m_a_level = a_level;
    m_b_level = b_level;

    // выводим полученные данные в текстбраузер
    QString result = " Получены коэффициенты от сервера:\n";
    result += QString("Коэффициенты концентрации:\n");
    result += QString("  a = %1\n").arg(a_conc, 0, 'f', 6);
    result += QString("  b = %1\n").arg(b_conc, 0, 'f', 6);
    result += QString("Коэффициенты уровня:\n");
    result += QString("  a = %1\n").arg(a_level, 0, 'f', 6);
    result += QString("  b = %1").arg(b_level, 0, 'f', 6);

    ui->textBrowser->append(result);

    plotRegressionLines(a_conc, b_conc, a_level, b_level);
    // если надо будет сохранить коэф.
    // concCoeffA = a_conc;
    // concCoeffB = b_conc;
    // levelCoeffA = a_level;
    // levelCoeffB = b_level;
}

void ControlPanel::slotDisconnected()
{
    ui->textBrowser->append("Отключено от сервера");
    ui->statusbar->showMessage("Отключено");
}


void ControlPanel::slotError(QAbstractSocket::SocketError error)
{
    QString errorMsg = "Ошибка: ";
    switch(error)
    {
    case QAbstractSocket::ConnectionRefusedError:
        errorMsg += "Сервер отказал в подключении";
        break;
    case QAbstractSocket::RemoteHostClosedError:
        errorMsg += "Сервер закрыл соединение";
        break;
    case QAbstractSocket::HostNotFoundError:
        errorMsg += "Сервер не найден";
        break;
    default:
        errorMsg += socket->errorString();
    }

    ui->textBrowser->append(errorMsg);
    QMessageBox::warning(this, "Ошибка сети", errorMsg);
}

void ControlPanel::on_actionConnect_triggered()
{
    // Если уже подключены - отключаемся
    if(socket->state() == QAbstractSocket::ConnectedState)
    {
        socket->disconnectFromHost();
        ui->textBrowser->append("Отключено от сервера");
        ui->statusbar->showMessage("Отключено");
        return;
    }

    // Показываем диалог для ввода IP и порта
    QString address;
    int port = 0;

    bool ok = showConnectionDialog(&address, &port);
    if (!ok) {
        ui->textBrowser->append("Подключение отменено");
        return;
    }

    // Пробуем подключиться
    ui->textBrowser->append("Подключаемся к " + address + ":" + QString::number(port));

    socket->connectToHost(address, port);

    if(socket->waitForConnected(3000))
    {
        ui->textBrowser->append(" Подключено к серверу");
        ui->statusbar->showMessage("Подключено");
    }
    else
    {
        ui->textBrowser->append(" Не удалось подключиться: " + socket->errorString());
        ui->statusbar->showMessage("Ошибка подключения");
    }
}

// Простой диалог ввода
bool ControlPanel::showConnectionDialog(QString* address, int* port)
{
    QDialog dialog(this);
    dialog.setWindowTitle("Подключение к серверу");
    dialog.setFixedSize(300, 150);

    QVBoxLayout *layout = new QVBoxLayout(&dialog);

    // IP адрес
    QHBoxLayout *ipLayout = new QHBoxLayout();
    QLabel *ipLabel = new QLabel("IP:", &dialog);
    QLineEdit *ipEdit = new QLineEdit(&dialog);
    ipEdit->setText("127.0.0.1");
    ipEdit->setPlaceholderText("127.0.0.1 или localhost");
    ipLayout->addWidget(ipLabel);
    ipLayout->addWidget(ipEdit);
    layout->addLayout(ipLayout);

    // Порт
    QHBoxLayout *portLayout = new QHBoxLayout();
    QLabel *portLabel = new QLabel("Порт:", &dialog);
    QSpinBox *portSpin = new QSpinBox(&dialog);
    portSpin->setRange(1, 65535);
    portSpin->setValue(8888);
    portLayout->addWidget(portLabel);
    portLayout->addWidget(portSpin);
    layout->addLayout(portLayout);

    layout->addStretch();

    // Кнопки
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    QPushButton *okButton = new QPushButton("Подключиться", &dialog);
    QPushButton *cancelButton = new QPushButton("Отмена", &dialog);

    buttonLayout->addStretch();
    buttonLayout->addWidget(okButton);
    buttonLayout->addWidget(cancelButton);
    layout->addLayout(buttonLayout);

    bool result = false;

    connect(okButton, &QPushButton::clicked, [&]() {
        *address = ipEdit->text().trimmed();
        *port = portSpin->value();

        if (address->isEmpty()) {
            QMessageBox::warning(&dialog, "Ошибка", "Введите IP адрес сервера");
            return;
        }

        result = true;
        dialog.accept();
    });

    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    dialog.exec();
    return result;
}

void ControlPanel::on_actionInformation_about_program_triggered()
{
    QString title = "О программе";
    QString text =
        "<h2>Информация о программе</h2>"

        "<p><strong>Проект:</strong> Мониторинг технологических параметров процесса смешения жидкостей<br>"
        "<strong>Технологии:</strong> C++, Qt</p>"

        "<p>Для ввода данных представляется две опции:<br>"
        "1. <strong>Ручной ввод</strong>, с помощью кнопки \"Ввести данные\"<br>"
        "2. <strong>Считывание данных из текстового файла</strong>. Для этого в меню выберите пункт "
        "<em>Файл→Загрузить данные</em>, после чего можете выбрать нужный вам текстовый файл.</p>"

        "<p><strong>Типы зависимостей:</strong><br>"
        "• Расход(кг/сек) - Концентрация(Кмоль/м³)<br>"
        "• Расход(кг/сек) - Уровень(дм)</p>"

        "<p>После ввода данных при нажатии кнопки <em>\"Построить график\"</em> программа выведет окно с графиком, "
        "на котором вы сможете увидеть 2 типа графиков:<br>"
        "1. Графики по точкам<br>"
        "2. Графики аппроксимации</p>";

    QMessageBox::about(this, title, text);
}

void ControlPanel::on_actionInformation_about_student_triggered()
{
    QString title = "Информация о разработчике";
    QString text =
        "<h2>Информация о разработчике</h2>"

        "<p><strong>1. Программу разработал студент 435 группы СПбГТИ(ТУ)</strong></p>"

        "<p><strong>Кафедра:</strong> САПР<br>"
        "<strong>Направление подготовки:</strong> 09.03.03, Прикладная информатика<br>"
        "<strong>Дисциплина:</strong> Вычислительные системы, сети и телекоммуникации/Операционные системы</p>"

        "<p><strong>Разработчик:</strong> Соколов Артём Алексеевич</p>"

        "<hr>"
        "<p style='font-size: 0.9em; color: #666;'>"
        "Санкт-Петербургский государственный технологический институт (технический университет)<br>"
        "Факультет информационных технологий и управления"
        "</p>";

    QMessageBox::about(this, title, text);
}

void Points::addPoint_flowRate(double NflowRate)
{
   flowRate.push_back(NflowRate);
}

void Points::addPoint_concentration(double Nconcentration)
{
    concentration.push_back(Nconcentration);
}

void Points::addPoint_level(double Nlevel)
{
    level.push_back(Nlevel);
}


void Points::addPoint(double NflowRate, double Nconcentration, double Nlevel)
{
    flowRate.push_back(NflowRate);
    concentration.push_back(Nconcentration);
    level.push_back(Nlevel);
}
    


void Points::clear()
{
    flowRate.clear();
    concentration.clear();
    level.clear();
}

void Points::removePoint(size_t index)
{
    if (index >= flowRate.size()) return;
    
    
    flowRate.erase(flowRate.begin() + index);
    concentration.erase(concentration.begin() + index);
    level.erase(level.begin() + index);
}

void Points::updatePoint(size_t index, double newFlowRate, double newConcentration, double newLevel)
{
    if(index < flowRate.size()) {
        flowRate[index] = newFlowRate;
        concentration[index] = newConcentration;
        level[index] = newLevel;
        
    }
}

void ControlPanel::on_add_data_Button_clicked()
{
    QDialog dialog(this);
    dialog.setWindowTitle("Добавление точки");
    dialog.setFixedSize(450, 280);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);

    QLabel *titleLabel = new QLabel("Введите параметры измерения", &dialog);
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    //Расход
    QHBoxLayout *flowLayout = new QHBoxLayout();
    QLabel *flowLabel = new QLabel("Расход (кг/с):", &dialog);
    QDoubleSpinBox *flowSpin = new QDoubleSpinBox(&dialog);
    flowSpin->setRange(0.0, 1000.0);
    flowSpin->setDecimals(3);
    flowSpin->setValue(1.0);  // начальное значение

    flowLayout->addWidget(flowLabel);
    flowLayout->addWidget(flowSpin);
    mainLayout->addLayout(flowLayout);


    //концетрация
    QHBoxLayout *concLayout = new QHBoxLayout();
    QLabel *concLabel = new QLabel("Концентрация (мг/м³):", &dialog);
    QDoubleSpinBox *concSpin = new QDoubleSpinBox(&dialog);
    concSpin->setRange(0.0, 10000.0);
    concSpin->setDecimals(3);

    concLayout->addWidget(concLabel);
    concLayout->addWidget(concSpin);
    mainLayout->addLayout(concLayout);

    //уровень
    QHBoxLayout *levelLayout = new QHBoxLayout();
    QLabel *levelLabel = new QLabel("Уровень (ДМ):", &dialog);
    QDoubleSpinBox *levelSpin = new QDoubleSpinBox(&dialog);
    levelSpin->setRange(-10000.0, 10000.0);
    levelSpin->setDecimals(3);

    levelLayout->addWidget(levelLabel);
    levelLayout->addWidget(levelSpin);
    mainLayout->addLayout(levelLayout);

    mainLayout->addStretch();

    QHBoxLayout *buttonLayout = new QHBoxLayout();
    QPushButton *addButton = new QPushButton("Добавить", &dialog);
    QPushButton *cancelButton = new QPushButton("Отмена", &dialog);

    addButton->setEnabled(false);

    buttonLayout->addStretch();
    buttonLayout->addWidget(addButton);
    buttonLayout->addWidget(cancelButton);
    mainLayout->addLayout(buttonLayout);

    auto checkInputs = [&]() {
        bool ok = flowSpin->value() >= 0.0 &&
                  concSpin->value() >= 0.0 &&
                  levelSpin->value() >= 0.0;
        addButton->setEnabled(ok);
    };

    connect(flowSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), checkInputs);
    connect(concSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), checkInputs);
    connect(levelSpin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), checkInputs);

    connect(addButton, &QPushButton::clicked, [&]() {
        double flow = flowSpin->value();
        double conc = concSpin->value();
        double lvl = levelSpin->value();


        pts.addPoint(flow, conc, lvl);
        qDebug() << pts.getFlowRate();
        qDebug() << pts.getConcentration();
        qDebug() << pts.getLevel();


        ui->listWidget_conc->addItem(QString::number(conc));
        ui->listWidget_level->addItem(QString::number(lvl));
        ui->listWidget_flowRate->addItem(QString::number(flow));


        dialog.accept();
    });

    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    dialog.exec();
}



void ControlPanel::on_pushButton_Delete_All_clicked()
{
    pts.clear();
    qDebug() << pts.getFlowRate();
    qDebug() << pts.getConcentration();
    qDebug() << pts.getLevel();
    ui->listWidget_conc->clear();
    ui->listWidget_level->clear();
    ui->listWidget_flowRate->clear();
}



void ControlPanel::on_deleteButton_clicked()
{
    if (!lastActiveList) return;

    int row = lastActiveList->currentRow();
    if (row < 0) return;

    delete ui->listWidget_conc->takeItem(row);
    delete ui->listWidget_level->takeItem(row);
    delete ui->listWidget_flowRate->takeItem(row);

    pts.removePoint(row);
}


void ControlPanel::editSelectedPoint(QListWidgetItem * /*item*/)
{
    if (!lastActiveList) return;

    int row = lastActiveList->currentRow();
    if (row < 0) return;

    double currentFlowRate = pts.getFlowRate()[row];
    double currentConcentration = pts.getConcentration()[row];
    double currentLevel = pts.getLevel()[row];


    QDialog dialog(this);
    dialog.setWindowTitle("Редактирование точки");
    dialog.setFixedSize(450, 280);

    QVBoxLayout *mainLayout = new QVBoxLayout(&dialog);

    QLabel *titleLabel = new QLabel("Измените концентрацию и уровень", &dialog);
    titleLabel->setAlignment(Qt::AlignCenter);
    mainLayout->addWidget(titleLabel);

    // Расход
    QHBoxLayout *flowLayout = new QHBoxLayout();
    QLabel *flowLabel = new QLabel("Расход (кг/с):", &dialog);
    QDoubleSpinBox *flowSpin = new QDoubleSpinBox(&dialog);
    flowSpin->setRange(0.0, 1000.0);
    flowSpin->setDecimals(3);
    flowSpin->setValue(currentFlowRate);

    flowLayout->addWidget(flowLabel);
    flowLayout->addWidget(flowSpin);
    mainLayout->addLayout(flowLayout);

    // концентрация
    QHBoxLayout *concLayout = new QHBoxLayout();
    QLabel *concLabel = new QLabel("Концентрация (мг/м³):", &dialog);
    QDoubleSpinBox *concSpin = new QDoubleSpinBox(&dialog);
    concSpin->setRange(0.0, 10000.0);
    concSpin->setDecimals(3);
    concSpin->setValue(currentConcentration);

    concLayout->addWidget(concLabel);
    concLayout->addWidget(concSpin);
    mainLayout->addLayout(concLayout);

    // уровень
    QHBoxLayout *levelLayout = new QHBoxLayout();
    QLabel *levelLabel = new QLabel("Уровень (ДМ):", &dialog);
    QDoubleSpinBox *levelSpin = new QDoubleSpinBox(&dialog);
    levelSpin->setRange(0.0, 10000.0);
    levelSpin->setDecimals(3);
    levelSpin->setValue(currentLevel);

    levelLayout->addWidget(levelLabel);
    levelLayout->addWidget(levelSpin);
    mainLayout->addLayout(levelLayout);

    mainLayout->addStretch();

    // Кнопки
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    QPushButton *saveButton = new QPushButton("Сохранить", &dialog);
    QPushButton *cancelButton = new QPushButton("Отмена", &dialog);

    buttonLayout->addStretch();
    buttonLayout->addWidget(saveButton);
    buttonLayout->addWidget(cancelButton);
    mainLayout->addLayout(buttonLayout);

    connect(saveButton, &QPushButton::clicked, [&]() {
        double newFlow = flowSpin->value();
        double newConc = concSpin->value();
        double newLevel = levelSpin->value();

        // обновляем точку
        pts.updatePoint(row, newFlow, newConc, newLevel);

        //обновляем списки
        ui->listWidget_conc->item(row)->setText(QString::number(newConc));
        ui->listWidget_level->item(row)->setText(QString::number(newLevel));
        ui->listWidget_flowRate->item(row)->setText(QString::number(newFlow));

        dialog.accept();
    });

    connect(cancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);

    dialog.exec();
}



//функция для отрпавки данных (точек) на сервер
void ControlPanel::sendPointsToServer()
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) {
        ui->textBrowser->append("Не подключен к серверу!");
        return;
    }

    // Создаем буфер
    QByteArray dataBuffer;
    QDataStream out(&dataBuffer, QIODevice::WriteOnly);
    out.setVersion(QDataStream::Qt_DefaultCompiledVersion);


    // Записываем данные
    qint32 sizeFlowRate = static_cast<qint32>(pts.getFlowRate().size());
    out << sizeFlowRate;
    qDebug() << "Отправляем размер FlowRate:" << sizeFlowRate;

    for (double FlowRate : pts.getFlowRate()) {
        out << FlowRate;
    }

    qint32 sizeConcentration = static_cast<qint32>(pts.getConcentration().size());
    out << sizeConcentration;
    qDebug() << "Отправляем размер Concentration:" << sizeConcentration;

    for (double Concentration : pts.getConcentration()) {
        out << Concentration;
    }

    qint32 sizeLevel = static_cast<qint32>(pts.getLevel().size());
    out << sizeLevel;
    qDebug() << "Отправляем размер Level:" << sizeLevel;

    for (double Level : pts.getLevel()) {
        out << Level;
    }

    // просто отправляем данные напрямую
    qint64 bytesWritten = socket->write(dataBuffer);

    if (bytesWritten == -1) {
        ui->textBrowser->append("Ошибка отправки: " + socket->errorString());
    } else {
        ui->textBrowser->append(QString("Отправлено %1 байт").arg(bytesWritten));
        qDebug() << "Успешно отправлено" << bytesWritten << "байт из" << dataBuffer.size();
    }


    socket->flush();
}

void ControlPanel::on_createagraphButton_clicked()
{
    if (pts.getFlowRate().empty() || pts.getConcentration().empty() || pts.getLevel().empty()) {
        QMessageBox::warning(this, "Ошибка", "Нет данных для отправки!");
        return;
    }

    if (socket->state() != QAbstractSocket::ConnectedState) {
        QMessageBox::warning(this, "Ошибка", "Не подключен к серверу!");
        return;
    }

    ui->textBrowser->append("Отправка данных на сервер...");

    clearPlot();

    // показ точек
    if(!pts.getFlowRate().empty()) {
        plotPoints();
    }

    sendPointsToServer();
}


/// графики !!


void ControlPanel::setupPlot()
{
    // простая настройка
    ui->customPlot->setInteraction(QCP::iRangeDrag, true);
    ui->customPlot->setInteraction(QCP::iRangeZoom, true);

    // создание 4ых графика
    ui->customPlot->addGraph(); // 0 - точки концентрации
    ui->customPlot->addGraph(); // 1 - точки уровня
    ui->customPlot->addGraph(); // 2 - линия концентрации
    ui->customPlot->addGraph(); // 3 - линия уровня

    // настройка стилей
    // синие круги - концентрация
    ui->customPlot->graph(0)->setPen(QPen(Qt::blue));
    ui->customPlot->graph(0)->setLineStyle(QCPGraph::lsNone);
    ui->customPlot->graph(0)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssCircle, 6));
     ui->customPlot->graph(0)->setName("Концентрация");

    // красные квадраты - уровень
    ui->customPlot->graph(1)->setPen(QPen(Qt::red));
    ui->customPlot->graph(1)->setLineStyle(QCPGraph::lsNone);
    ui->customPlot->graph(1)->setScatterStyle(QCPScatterStyle(QCPScatterStyle::ssSquare, 6));
    ui->customPlot->graph(1)->setName("Уровень");

    // синяя линия
    ui->customPlot->graph(2)->setPen(QPen(Qt::blue, 2));
    ui->customPlot->graph(2)->setName("Аппрокс. концентрации");

    // красная линия
    ui->customPlot->graph(3)->setPen(QPen(Qt::red, 2));
    ui->customPlot->graph(3)->setName("Аппрокс. уровня");

    // подключаю легенду
    ui->customPlot->legend->setVisible(true);
    ui->customPlot->legend->setBrush(QColor(255, 255, 255, 200));
    ui->customPlot->legend->setBorderPen(QPen(Qt::black, 1));
    ui->customPlot->legend->setFont(QFont("Arial", 10));


    ui->customPlot->replot();
}

void ControlPanel::plotPoints()
{
    if(pts.getFlowRate().empty()) return;

    QVector<double> flowRateVals, concVals, levelVals;
    int n = pts.getFlowRate().size();

    for(int i = 0; i < n; i++) {
        flowRateVals.append(pts.getFlowRate()[i]);
        concVals.append(pts.getConcentration()[i]);
        levelVals.append(pts.getLevel()[i]);
    }

    ui->customPlot->graph(0)->setData(flowRateVals, concVals);
    ui->customPlot->graph(1)->setData(flowRateVals, levelVals);
    ui->customPlot->rescaleAxes();
}

void ControlPanel::plotRegressionLines(double a_conc, double b_conc, double a_level, double b_level)
{
    if(pts.getFlowRate().empty()) return;

    int n = pts.getFlowRate().size();

    // точки для линиий
    QVector<double> xFlowRate, yConcLine, yLevelLine;

    for(int i = 0; i < n; i++) {
        xFlowRate.append(pts.getFlowRate()[i]);
        yConcLine.append(a_conc + b_conc * i);
        yLevelLine.append(a_level + b_level * i);
    }

    ui->customPlot->graph(2)->setData(xFlowRate, yConcLine);
    ui->customPlot->graph(3)->setData(xFlowRate, yLevelLine);
    ui->customPlot->replot();
}

void ControlPanel::clearPlot()
{
    // очищаем данные на всех графиках
    for(int i = 0; i < ui->customPlot->graphCount(); i++) {
        ui->customPlot->graph(i)->data()->clear();
    }
    ui->customPlot->replot();
}

// конец графиков

void ControlPanel::on_actionSave_data_triggered()
{

    QString baseName = QFileDialog::getSaveFileName(this, "Сохранить данные", QDir::homePath(), "Текстовые файлы (*.txt)");

    if (baseName.isEmpty()) return;

    // убираем расширение если есть
    if (baseName.endsWith(".txt", Qt::CaseInsensitive)) {
        baseName = baseName.left(baseName.length() - 4);
    }

    // сохраняем всё
    if (saveAllData(baseName)) {
        ui->textBrowser->append("Данные успешно сохранены");
    }
}

bool ControlPanel::saveAllData(const QString& baseFileName)
{
    // cохраняем точки
    QString pointsFile = baseFileName + "_points.txt";
    if (!savePoints(pointsFile)) return false;

    // cохраняем коэффициенты (если они есть)
    if (m_a_conc != 0 || m_b_conc != 0 || m_a_level != 0 || m_b_level != 0) {
        QString coeffFile = baseFileName + "_coefficients.txt";
        if (!saveCoefficients(coeffFile)) return false;
    }
    else
    {
        qDebug() << "coeff is clear";
    }

    // cохраняем график (если есть)
    if (ui->customPlot->graphCount() > 0) {
        QString graphFile = baseFileName + "_graph.png";
        if (!saveGraphImage(graphFile)) return false;
    }

    return true;
}

//  СОХРАНЕНИЕ ТОЧЕК!!!!!
bool ControlPanel::savePoints(const QString& fileName)
{
    if (pts.getFlowRate().empty() || pts.getConcentration().empty() || pts.getLevel().empty()) {
        QMessageBox::warning(this, "Ошибка", "Нет данных для сохранения");
        return false;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка",
                             "Не удалось создать файл:\n" + file.errorString());
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    // записываем параметры через пробел
    for (size_t i = 0; i < pts.getFlowRate().size(); ++i) {
        out << QString::number(pts.getFlowRate()[i], 'f', 6) << " "
            << QString::number(pts.getConcentration()[i], 'f', 6) << " "
            << QString::number(pts.getLevel()[i], 'f', 6) << "\n";
    }

    file.close();
    ui->textBrowser->append("Сохранены точки: " + QFileInfo(fileName).fileName());
    return true;
}

// СОХРАНЕНИЕ КОЭФФИЦИЕНТОВ
bool ControlPanel::saveCoefficients(const QString& fileName)
{
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось создать файл:\n" + file.errorString());
        return false;
    }

    QTextStream out(&file);
    out.setEncoding(QStringConverter::Utf8);

    out << "# Коэффициенты линейной регрессии\n";
    out << "# Формула: y = a + b*x\n\n";

    out << "КОНЦЕНТРАЦИЯ:\n";
    out << "a = " << QString::number(m_a_conc, 'f', 6) << "\n";
    out << "b = " << QString::number(m_b_conc, 'f', 6) << "\n";
    out << "y = " << QString::number(m_a_conc, 'f', 3)
        << " + " << QString::number(m_b_conc, 'f', 3) << "*x\n\n";

    out << "УРОВЕНЬ:\n";
    out << "a = " << QString::number(m_a_level, 'f', 6) << "\n";
    out << "b = " << QString::number(m_b_level, 'f', 6) << "\n";
    out << "y = " << QString::number(m_a_level, 'f', 3)
        << " + " << QString::number(m_b_level, 'f', 3) << "*x\n";

    file.close();
    ui->textBrowser->append("Сохранены коэффициенты: " + QFileInfo(fileName).fileName());
    return true;
}

// СОХРАНЕНИЕ ГРАФИКА
bool ControlPanel::saveGraphImage(const QString& fileName)
{
    if (ui->customPlot->graphCount() == 0) {
        return false;
    }

    // если захочу поменять с пнг на что то другое ->
    bool success = ui->customPlot->savePng(fileName, 800, 600);

    if (success) {
        ui->textBrowser->append("Сохранён график: " + QFileInfo(fileName).fileName());
    }

    return success;
}

bool ControlPanel::loadPointsForCalculation(const QString& fileName)
{
    QFile file(fileName);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "Ошибка", "Не удалось открыть файл:\n" + file.errorString());
        return false;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    QVector<double> loadedFlow, loadedConc, loadedLevel;
    int lineNum = 0;
    int errorCount = 0;
    QStringList errorMessages;

    // Лимиты значений (можно настроить под свои нужды)
    const double MAX_FLOW = 1000.0;      // максимальный расход, кг/с
    const double MAX_CONC = 10000.0;     // максимальная концентрация, мг/м³
    const double MAX_LEVEL = 10000.0;    // максимальный уровень, дм

    while (!in.atEnd()) {
        QString line = in.readLine().trimmed();
        lineNum++;

        // пропускаем пустые строки
        if (line.isEmpty()) continue;

        // пропускаем комментарии (если начинается с #)
        if (line.startsWith('#')) continue;

        // разбиваем по пробелам/табуляции
        QStringList parts = line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);

        if (parts.size() < 3) {
            QString error = QString("Строка %1: требуется 3 значения (расход концентрация уровень), получено %2")
                                .arg(lineNum).arg(parts.size());
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        bool ok1, ok2, ok3;
        double flow = parts[0].toDouble(&ok1);
        double conc = parts[1].toDouble(&ok2);
        double level = parts[2].toDouble(&ok3);

        // Проверка корректности чисел
        if (!ok1 || !ok2 || !ok3) {
            QString error = QString("Строка %1: неверный формат чисел").arg(lineNum);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        // Проверка на отрицательные значения
        if (flow < 0) {
            QString error = QString("Строка %1: расход не может быть отрицательным (%2)")
                                .arg(lineNum).arg(flow);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        if (conc < 0) {
            QString error = QString("Строка %1: концентрация не может быть отрицательной (%2)")
                                .arg(lineNum).arg(conc);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        if (level < 0) {
            QString error = QString("Строка %1: уровень не может быть отрицательным (%2)")
                                .arg(lineNum).arg(level);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        // Проверка на слишком большие значения
        if (flow > MAX_FLOW) {
            QString error = QString("Строка %1: расход слишком велик (%2 > %3)")
                                .arg(lineNum).arg(flow).arg(MAX_FLOW);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        if (conc > MAX_CONC) {
            QString error = QString("Строка %1: концентрация слишком велика (%2 > %3)")
                                .arg(lineNum).arg(conc).arg(MAX_CONC);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        if (level > MAX_LEVEL) {
            QString error = QString("Строка %1: уровень слишком велик (%2 > %3)")
                                .arg(lineNum).arg(level).arg(MAX_LEVEL);
            errorMessages.append(error);
            errorCount++;
            continue;
        }

        // // Проверка на нулевые значения
        // if (flow == 0) {
        //     qDebug() << "Предупреждение: строка" << lineNum << "- расход равен 0";
        // }

        // if (conc == 0) {
        //     qDebug() << "Предупреждение: строка" << lineNum << "- концентрация равна 0";
        // }

        // if (level == 0) {
        //     qDebug() << "Предупреждение: строка" << lineNum << "- уровень равен 0";
        // }

        // Все проверки пройдены - добавляем данные
        loadedFlow.append(flow);
        loadedConc.append(conc);
        loadedLevel.append(level);
    }

    file.close();

    // показать ошибки
    if (errorCount > 0) {
        QString errorReport = QString("Обнаружено %1 ошибок в файле:\n\n").arg(errorCount);
        for (int i = 0; i < qMin(5, errorMessages.size()); i++) {
            errorReport += errorMessages[i] + "\n";
        }
        if (errorMessages.size() > 5) {
            errorReport += QString("... и еще %1 ошибок\n").arg(errorMessages.size() - 5);
        }
        errorReport += "\nНекорректные строки пропущены.";

        QMessageBox::warning(this, "Предупреждение", errorReport);
    }

    // проверка на пустые данные
    if (loadedFlow.empty()) {
        QMessageBox::warning(this, "Ошибка", "Файл не содержит корректных данных");
        return false;
    }

    // проверка согласованности размеров
    if (loadedFlow.size() != loadedConc.size() || loadedFlow.size() != loadedLevel.size()) {
        QMessageBox::warning(this, "Ошибка",
                             QString("Несовпадение количества данных:\n"
                                     "Расход: %1, Концентрация: %2, Уровень: %3")
                                 .arg(loadedFlow.size())
                                 .arg(loadedConc.size())
                                 .arg(loadedLevel.size()));
        return false;
    }

    // проверка на минимальное количество точек
    if (loadedFlow.size() < 2) {
        QMessageBox::warning(this, "Ошибка",
                             QString("Недостаточно данных для расчета.\n"
                                     "Требуется минимум 2 точки, получено: %1")
                                 .arg(loadedFlow.size()));
        return false;
    }

    // заменяем текущие данные
    pts.clear();
    for (int i = 0; i < loadedFlow.size(); ++i) {
        pts.addPoint(loadedFlow[i], loadedConc[i], loadedLevel[i]);
    }

    qDebug() << "Загружено" << loadedFlow.size() << "точек из" << fileName;

    // Информация для пользователя
    QString infoMsg = QString("Загружено %1 точек измерений\n"
                              "Диапазон расходов: %2 - %3 кг/с\n"
                              "Диапазон концентраций: %4 - %5 мг/м³\n"
                              "Диапазон уровней: %6 - %7 дм")
                          .arg(loadedFlow.size())
                          .arg(*std::min_element(loadedFlow.begin(), loadedFlow.end()))
                          .arg(*std::max_element(loadedFlow.begin(), loadedFlow.end()))
                          .arg(*std::min_element(loadedConc.begin(), loadedConc.end()))
                          .arg(*std::max_element(loadedConc.begin(), loadedConc.end()))
                          .arg(*std::min_element(loadedLevel.begin(), loadedLevel.end()))
                          .arg(*std::max_element(loadedLevel.begin(), loadedLevel.end()));

    ui->textBrowser->append(infoMsg);
    ui->statusbar->showMessage(QString("Загружено %1 точек").arg(loadedFlow.size()), 3000);

    return true;
}


void ControlPanel::on_actionUpload_data_triggered()
{

    QString fileName = QFileDialog::getOpenFileName(this, "Загрузить данные для расчёта", QDir::homePath(), "Текстовые файлы (*.txt);;Все файлы (*)");

    if (fileName.isEmpty()) return;

    if (loadPointsForCalculation(fileName)) {
        ui->textBrowser->append(" Данные загружены для расчёта");

        // показываем точки в интерфейсе
        ui->listWidget_conc->clear();
        ui->listWidget_level->clear();
        ui->listWidget_flowRate->clear();

        for (size_t i = 0; i < pts.getFlowRate().size(); ++i) {
            ui->listWidget_flowRate->addItem(QString::number(pts.getFlowRate()[i], 'f', 3));
            ui->listWidget_conc->addItem(QString::number(pts.getConcentration()[i], 'f', 3));
            ui->listWidget_level->addItem(QString::number(pts.getLevel()[i], 'f', 3));
        }

        // можно и сразу отправить на сервер
        // sendPointsToServer();
    }

}


