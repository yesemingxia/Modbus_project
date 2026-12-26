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
    m_respTimer = new QTimer(this);

    //设置定时器
    m_pollTimer->setInterval(10000);
    m_respTimer->setSingleShot(true); //单次触发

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
    //回复定时器触发
    connect(m_respTimer,&QTimer::timeout,this,&MainWindow::onResponseTimeout);


}

MainWindow::~MainWindow()
{
    delete ui;
}

//更新按钮的槽函数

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

//这个函数就是开串口的那个按钮的槽函数

void MainWindow::toggleSerial()
{
    // 已经打开 → 这次点击就是关闭
    if(m_serial->isOpen()){
        m_serial->close();
        m_pollTimer->stop();

        m_respTimer->stop();
        m_rxBuffer.clear();
        m_retryCount = 0;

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
    m_pollTimer->start();
    ui->cmbBaud->setEnabled(false);
    ui->cmbPort->setEnabled(false);

}

//读的槽函数

void MainWindow::onSerialReadyRead()
{
    const QByteArray data = m_serial->readAll();
    if (data.isEmpty())
        return;

    const QString hex = QString::fromLatin1(data.toHex(' ')).toUpper();
    ui->txtlog->appendPlainText(QStringLiteral("RX %1 %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")), hex));

    m_rxBuffer.append(data);

    // 循环：从缓冲里尽量切出完整帧
    while (m_rxBuffer.size() >= 2) {
        // 帧头不是本从站地址 → 丢 1 字节重新同步
        if (static_cast<quint8>(m_rxBuffer[0]) != 1) {
            m_rxBuffer.remove(0, 1);
            continue;
        }
        const quint8 func = static_cast<quint8>(m_rxBuffer[1]);
        int expected = 0;
        if (func == 0x03) {
            if (m_rxBuffer.size() < 3)
                break;                                      // 连字节数都还没收到
            expected = 3 + static_cast<quint8>(m_rxBuffer[2]) + 2;   // 地址+功能+字节数+数据+CRC2
        } else if (func == 0x83) {
            expected = 1 + 1 + 1 + 2;                       // 地址+0x83+异常码+CRC2 = 5
        } else {
            m_rxBuffer.remove(0, 1);                        // 不认识的功能码，重同步
            continue;
        }
        if (m_rxBuffer.size() < expected)
            break;                                          // 半帧，等下一批

        //这里切包 前面在 数据处理
        const QByteArray frame = m_rxBuffer.left(expected);
        m_rxBuffer.remove(0, expected);

        const ModbusRtu::ReadHoldingResult res =
            ModbusRtu::parseReadHoldingResponse(frame, 1, 4);

        // 收到完整一帧（不管正常还是异常）：停止超时计时，重试次数清零
        m_respTimer->stop();
        m_retryCount = 0;

        if (!res.ok) {
            ui->txtlog->appendPlainText(QStringLiteral("解析失败：%1").arg(res.error));
            continue;
        }

        //解析完 添加数据
        for (int i = 0; i < res.values.size() && i < ui->tablePoints->rowCount(); ++i) {
            if (QTableWidgetItem *it = ui->tablePoints->item(i, 2))
                it->setText(QString::number(res.values[i]));
        }
        ui->lbstate->setText(QStringLiteral("已连接"));
    }
}


//发送的槽函数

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

//添加日志的槽函数

void MainWindow::pollRegisters()
{
    if(!m_serial->isOpen()){
        return ;
    }
    m_retryCount = 0;
    sendReadRequest();
}

void MainWindow::sendReadRequest()
{
    m_lastReq = ModbusRtu::buildReadHoldingRequest(1, 0, 4);
    m_serial->write(m_lastReq);
    ui->txtlog->appendPlainText(QStringLiteral("TX %1 %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                         QString::fromLatin1(m_lastReq.toHex(' ')).toUpper()));
    m_respTimer->start(200);       // 200ms 内等不到完整应答算超时
}

void MainWindow::onResponseTimeout()
{
    if (m_retryCount < 2) {
        ++m_retryCount;
        ui->txtlog->appendPlainText(QStringLiteral("响应超时，第 %1 次重发").arg(m_retryCount));
        m_rxBuffer.clear();                    // 丢掉可能收到的半截脏数据
        m_serial->write(m_lastReq);
        ui->txtlog->appendPlainText(QStringLiteral("TX %1 %2")
                                        .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                             QString::fromLatin1(m_lastReq.toHex(' ')).toUpper()));
        m_respTimer->start(200);
        return;
    }
    // 重试用完仍无应答
    m_respTimer->stop();
    m_retryCount = 0;
    m_rxBuffer.clear();
    ui->txtlog->appendPlainText(QStringLiteral("从站无响应（已重试 2 次）"));
    ui->lbstate->setText(QStringLiteral("从站无响应"));
}
