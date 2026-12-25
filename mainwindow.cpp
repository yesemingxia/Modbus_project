#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QSerialPortInfo>
#include "QIcon"
#include "QDebug"
#include "QList"
#include <QMessageBox>
#include <QTime>
#include <QTimer>
#include"modbus/modbusrtu.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle(QStringLiteral("上位机监控"));

    //变量初始化
    m_serial = new QSerialPort(this);
    m_pollTimer = new QTimer(this);

    // 点表：4 个保持寄存器（地址 0~3）
    const struct { const char *name;
        const char *unit;
    } pts[4] = {
        {"温度", "℃"},
        {"压力", "MPa"},
        {"状态", ""},
        {"报警码", ""}
    };

    ui->tablePoints->setRowCount(4);
    for (int i = 0; i < 4; ++i) {
        ui->tablePoints->setItem(i, 0, new QTableWidgetItem(QString::number(i)));
        ui->tablePoints->setItem(i, 1, new QTableWidgetItem(QString::fromUtf8(pts[i].name)));
        ui->tablePoints->setItem(i, 2, new QTableWidgetItem(QStringLiteral("--")));
        ui->tablePoints->setItem(i, 3, new QTableWidgetItem(QString::fromUtf8(pts[i].unit)));
    }


    QIcon icon(QStringLiteral(":/source/cuiruonilan.png"));
    if (icon.isNull())
        qDebug()<<"icon is null";
    this->setWindowIcon(icon);

    const QList<int> bauds ={9600, 19200, 38400, 57600, 115200};
    for (int b :bauds){
        ui->cmbBaud->addItem(QString::number(b),b);
    }
    ui->cmbBaud->setCurrentText(QStringLiteral("115200"));

    //扫本机 串口 刷新按钮可以 重复刷新
    refreshPorts();
    connect(ui->btnRefresh,&QPushButton::pressed,this,&MainWindow::refreshPorts);
    //串口开关
    connect(ui->btnOpen,&QPushButton::pressed,this,&MainWindow::toggleSerial);
    //读
    connect(m_serial,&QSerialPort::readyRead,this,&MainWindow::onSerialReadyRead);
    //发
    connect(ui->btnSend,&QPushButton::pressed,this,&MainWindow::sendData);
    //超时
    connect(m_pollTimer,&QTimer::timeout,this,&MainWindow::pollRegisters);

}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::refreshPorts(){
    ui->cmbPort->clear();
    const auto ports = QSerialPortInfo::availablePorts();
    for(const auto& port : ports){
        ui->cmbPort->addItem(port.portName());
        ui->cmbPort->setItemData(ui->cmbPort->count()-1,
                                 port.description(),Qt::ToolTipRole);
    }
    if(ports.isEmpty())
        ui->cmbPort->addItem(QStringLiteral("(未发现串口)"));


}

void MainWindow::toggleSerial()
{
    // 已经打开 → 这次点击就是关闭
    if(m_serial->isOpen()){
        m_serial->close();
        m_pollTimer->stop();
        ui->btnOpen->setText(QStringLiteral("打开串口"));
        ui->lbstate->setText(QStringLiteral("未连接"));
        ui->cmbBaud->setEnabled(true);
        ui->cmbPort->setEnabled(true);
        return ;
    }


    //没打开->用当前下拉框选择去打开
    const auto portname = ui->cmbPort->currentText();
    if(portname.isEmpty() || portname.startsWith(QLatin1Char('('))){
        QMessageBox::warning(this,QStringLiteral("提示"),
                             QStringLiteral("没有串口可用,请检查设备后点“刷新”"));
        return ;
    }

    m_serial->setPortName(portname);                            // 要打开哪个串口，如 COM3
    m_serial->setBaudRate(ui->cmbBaud->currentData().toInt());  // 波特率：取当前项存的 userData
    m_serial->setDataBits(QSerialPort::Data8);                  // 数据位 8 位
    m_serial->setParity(QSerialPort::NoParity);                 // 无校验
    m_serial->setStopBits(QSerialPort::OneStop);                // 停止位 1 位
    m_serial->setFlowControl(QSerialPort::NoFlowControl);       // 无流控


    if(!m_serial->open(QIODevice::ReadWrite)){
        QMessageBox::critical(this,QStringLiteral("打开失败"),
                              QStringLiteral("打开%1失败%2").arg(portname,m_serial->errorString()));

        return;
    }

    ui->btnOpen->setText(QStringLiteral("关闭串口"));
    ui->lbstate->setText(QStringLiteral("已连接"));
    ui->cmbBaud->setEnabled(false);
    ui->cmbPort->setEnabled(false);

}

void MainWindow::onSerialReadyRead()
{
    const auto data = m_serial->readAll();
    if(data.isEmpty()){
        return ;
    }

    const auto hex = QString::fromLatin1(data.toHex(' ').toUpper());
    ui->txtlog->appendPlainText(QStringLiteral("RX %1 %2").
                                arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),hex));


}

void MainWindow::sendData()
{
    if(!m_serial->isOpen()){
        QMessageBox::warning(this,QStringLiteral("提示")
                             ,QStringLiteral("请先打开串口"));
        return ;
    }

    QString text = ui->edtSend->text().trimmed();
    text.remove(QLatin1Char(' '));
    const auto bytes = QByteArray::fromHex(text.toLatin1());
    if(bytes.isEmpty()){
        QMessageBox::warning(this, QStringLiteral("提示"),
                             QStringLiteral("请输入十六进制字节，如 41 42 43"));
        return;
    }

    if(m_serial->write(bytes) == -1){
        QMessageBox::warning(this, QStringLiteral("发送失败"), m_serial->errorString());
        return;
    }

    ui->txtlog->appendPlainText(QStringLiteral("TX %1 %2").
                                arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                 QString::fromLatin1(bytes.toHex(' ')).toUpper()));

    ui->edtSend->clear();

}

void MainWindow::pollRegisters()
{
    if(!m_serial->isOpen()){
        return ;
    }
    const auto req = ModbusRtu::buildReadHoldingRequest(1,0,4);
    m_serial->write(req);
    ui->txtlog->appendPlainText(QStringLiteral("TX %1 %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                         QString::fromLatin1(req.toHex(' ')).toUpper()));
}
