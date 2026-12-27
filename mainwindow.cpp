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
#include "modbus/modbustcp.h"
#include "modbus/byteorder.h"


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
    m_tcp = new QTcpSocket(this);
    //设置定时器
    m_pollTimer->setInterval(10000);
    m_respTimer->setSingleShot(true); //单次触发

    // 点表：4 个保持寄存器（地址 0~3）
    m_points = defaultPointTable();

    ui->tablePoints->setRowCount(m_points.size());
    for (int i = 0; i < m_points.size(); ++i) {
        const auto& p = m_points.at(i);
        ui->tablePoints->setItem(i, 0, new QTableWidgetItem(QString::number(i)));
        ui->tablePoints->setItem(i, 1, new QTableWidgetItem(p.name));
        ui->tablePoints->setItem(i, 2, new QTableWidgetItem(QStringLiteral("--")));
        ui->tablePoints->setItem(i, 3, new QTableWidgetItem(p.unit));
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

    // 写寄存器下拉框：显示“地址 名称”，userData 存协议地址
    for(const auto& p:m_points){
        ui->cmbWritePoint->addItem(QStringLiteral("%1 %2").arg(p.addr).arg(p.name),p.addr);
    }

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

    //写寄存器发送信息
    connect(ui->btnWrite, &QPushButton::clicked, this, &MainWindow::onWriteClicked);

    // TCP 连接：连接按钮 + socket 状态信号
    connect(ui->btnTcpConnect, &QPushButton::clicked, this, &MainWindow::onTcpConnectClicked);
    connect(m_tcp, &QTcpSocket::connected, this, &MainWindow::onTcpConnected);
    connect(m_tcp, &QTcpSocket::disconnected, this, &MainWindow::onTcpDisconnected);
    connect(m_tcp, &QAbstractSocket::errorOccurred, this, &MainWindow::onTcpError);

    // TCP 收到数据
    connect(m_tcp, &QTcpSocket::readyRead, this, &MainWindow::onTcpReadyRead);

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
        }else if(func == 0x06){
            expected = 8;                                   // 地址+0x06+寄存器地址2B+写入值2B+CRC2
        }else if (func == 0x86){
            expected = 5;                                   // 地址+0x86+异常码+CRC2
        }
        else {
            m_rxBuffer.remove(0, 1);                        // 不认识的功能码，重同步
            continue;
        }
        if (m_rxBuffer.size() < expected)
            break;                                          // 半帧，等下一批

        //这里切包 前面在 数据处理
        const QByteArray frame = m_rxBuffer.left(expected);
        m_rxBuffer.remove(0, expected);

        // 写寄存器应答：0x06 正常回显 / 0x86 异常应答
        if(func == 0x06 || func == 0x86){
            m_respTimer->stop();
            m_retryCount=0;

            const QString rxHex = QString::fromLatin1(frame.toHex(' ')).toUpper();
            if (func == 0x86) {
                static const char *names[] = {"", "非法功能", "非法数据地址", "非法数据值", "从站设备故障"};
                const quint8 code = static_cast<quint8>(frame[2]);
                const QString name = (code >= 1 && code <= 4) ? QString::fromUtf8(names[code])
                                                              : QStringLiteral("未知异常");
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器失败：从站异常应答：%1（异常码 %2）")
                                                .arg(name).arg(code));
            } else if (frame == m_lastReq) {
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器成功（回显校验通过）：%1").arg(rxHex));
            } else {
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器失败：回显与请求不一致：%1").arg(rxHex));
            }
            ui->lbstate->setText(QStringLiteral("已连接"));

            m_pollTimer->start();   // 写事务结束，恢复轮询
            pollRegisters();        // 立刻读一次，让表格马上看到新值
            continue;

        }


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
            const PointDef &p = m_points.at(i);
            const double eng = res.values.at(i) * p.scale;
            if (QTableWidgetItem *it = ui->tablePoints->item(i, 2))
                it->setText(QString::number(eng, 'f', p.decimals));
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

//写单个保持寄存器(0x06)
void MainWindow::onWriteClicked()
{
    if(!m_serial->isOpen()){
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先打开串口"));
        return ;
    }

    const quint16 addr = static_cast<quint16>(ui->cmbWritePoint->currentData().toUInt());
    const quint16 value = static_cast<quint16>(ui->spinWriteValue->value());

    // 写事务期间暂停轮询，避免下一个 10 秒的读请求把 m_lastReq 顶掉
    m_pollTimer->stop();
    m_respTimer->stop();
    m_rxBuffer.clear();
    m_retryCount = 0;

    m_lastReq = ModbusRtu::buildWriteSingleRequest(1,addr,value);
    if (m_serial->write(m_lastReq) == -1) {
        QMessageBox::warning(this, QStringLiteral("发送失败"), m_serial->errorString());
        m_pollTimer->start();
        return;
    }

    ui->txtlog->appendPlainText(QStringLiteral("TX %1 %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                         QString::fromLatin1(m_lastReq.toHex(' ')).toUpper()));
    m_respTimer->start(200);
}

//添加日志的槽函数

void MainWindow::pollRegisters()
{
    const bool tcpOk = (m_tcp->state() == QAbstractSocket::ConnectedState);
    if(!m_serial->isOpen() &&!tcpOk){
        return ;
    }
    m_retryCount = 0;
    sendReadRequest();
}

void MainWindow::sendReadRequest()
{
    if(m_tcp->state() == QAbstractSocket::ConnectedState){
        m_lastReq = ModbusTcp::buildReadHoldingRequest(++m_tcpTransId,1,0,4);
        m_tcp->write(m_lastReq);
    }else{
        m_lastReq = ModbusRtu::buildReadHoldingRequest(1, 0, 4);
        m_serial->write(m_lastReq);
    }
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
        if (m_tcp->state() == QAbstractSocket::ConnectedState)
            m_tcp->write(m_lastReq);
        else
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
    if (m_tcp->state() == QAbstractSocket::ConnectedState)
        ui->lbTcpState->setText(QStringLiteral("从站无响应"));
    else
        ui->lbstate->setText(QStringLiteral("从站无响应"));
    m_pollTimer->start();// 写事务超时也要恢复轮询，否则以后不再刷新
}


//TCP 连接按钮：未连接→发起连接；已连接→断开
void MainWindow::onTcpConnectClicked()
{
    const auto state = m_tcp->state();

    //按钮开关
    if (state == QAbstractSocket::UnconnectedState) {
        const QString ip = ui->edtTcpIp->text().trimmed();
        const quint16 port = static_cast<quint16>(ui->spinTcpPort->value());
        if (ip.isEmpty()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请输入 IP 地址"));
            return;
        }
        if (m_serial->isOpen()) {
            QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先关闭串口再连接 TCP"));
            return;
        }
        ui->lbTcpState->setText(QStringLiteral("连接中..."));
        ui->btnTcpConnect->setText(QStringLiteral("取消"));    // 连接中可点：取消
        ui->edtTcpIp->setEnabled(false);
        ui->spinTcpPort->setEnabled(false);
        ui->btnOpen->setEnabled(false);                        // 连接期间也别让开串口
        m_tcp->connectToHost(ip, port);
    } else if (state == QAbstractSocket::HostLookupState ||
               state == QAbstractSocket::ConnectingState) {
        m_tcp->abort();                                        // 立刻取消，不等系统超时
        ui->lbTcpState->setText(QStringLiteral("未连接"));
        ui->btnTcpConnect->setText(QStringLiteral("连接"));
        ui->edtTcpIp->setEnabled(true);
        ui->spinTcpPort->setEnabled(true);
        ui->btnOpen->setEnabled(true);
        ui->txtlog->appendPlainText(QStringLiteral("TCP 连接已取消"));
    } else if (state == QAbstractSocket::ConnectedState) {
        m_tcp->disconnectFromHost();                           // 正常断开 → disconnected 槽复位界面
    }
}

void MainWindow::onTcpConnected()
{
    // ui->btnTcpConnect->setEnabled(false);
    ui->btnTcpConnect->setText(QStringLiteral("断开"));
    ui->edtTcpIp->setEnabled(false);
    ui->spinTcpPort->setEnabled(false);
    ui->btnOpen->setEnabled(false);// 串口 / TCP 二选一
    ui->lbTcpState->setText(QStringLiteral("已连接"));
    ui->txtlog->appendPlainText(QStringLiteral("TCP 已连接：%1:%2")
                                    .arg(ui->edtTcpIp->text(), QString::number(ui->spinTcpPort->value())));
    m_tcpTransId = 0;
    m_rxBuffer.clear();
    m_retryCount = 0;
    m_pollTimer->start();
    pollRegisters();        // 连上立刻读一次


}

void MainWindow::onTcpDisconnected()
{
    m_pollTimer->stop();
    m_respTimer->stop();
    m_rxBuffer.clear();
    m_retryCount = 0;
    ui->btnTcpConnect->setEnabled(true);
    ui->btnTcpConnect->setText(QStringLiteral("连接"));
    ui->edtTcpIp->setEnabled(true);
    ui->spinTcpPort->setEnabled(true);
    ui->btnOpen->setEnabled(true);
    ui->lbTcpState->setText(QStringLiteral("未连接"));
    ui->txtlog->appendPlainText(QStringLiteral("TCP 已断开"));
}

void MainWindow::onTcpError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError);
    ui->txtlog->appendPlainText(QStringLiteral("TCP 错误：%1").arg(m_tcp->errorString()));
    // 连接被拒绝 / 找不到主机时不会触发 connected/disconnected，要在这里把界面恢复
    if (m_tcp->state() == QAbstractSocket::UnconnectedState) {
        ui->btnTcpConnect->setEnabled(true);
        ui->btnTcpConnect->setText(QStringLiteral("连接"));
        ui->edtTcpIp->setEnabled(true);
        ui->spinTcpPort->setEnabled(true);
        ui->btnOpen->setEnabled(true);
        ui->lbTcpState->setText(QStringLiteral("未连接"));
    }
}

void MainWindow::onTcpReadyRead()
{
    const auto data = m_serial->readAll();
    if (data.isEmpty())
        return ;

    ui->txtlog->appendPlainText(QStringLiteral("RX %1 %2")
                                    .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                         QString::fromLatin1(data.toHex(' ')).toUpper()));

    //加到缓冲区
    m_rxBuffer.append(data);

    //粘包处理
    while(m_rxBuffer.size() >= 6){

        const auto length = ByteOrder::readBig16(m_rxBuffer,4);

        if(length < 2){
            //不符合帧 丢一帧
            m_rxBuffer.remove(0,1);
            continue;
        }

        const auto total = 6 + length;
        if(m_rxBuffer.size() < total)
            break;          //半包 等下一次

        const auto frame = m_rxBuffer.left(total);
        m_rxBuffer.remove(0,total);

        const auto func = static_cast<quint8>(frame[7]);

        // 写单个寄存器的应答：0x06 正常（12 字节原样回显）/ 0x86 异常（9 字节）
        if(func == 0x06 || func == 0x86){
            //必备节目 就是 暂停计数 完事 能发消息
            m_respTimer->stop();
            m_retryCount = 0;

            const QString rxHex = QString::fromLatin1(frame.toHex(' ')).toUpper();

            if(func == 0x86){
                static const char *names[] = {"", "非法功能", "非法数据地址", "非法数据值", "从站设备故障"};
                const quint8 code = (frame.size() >= 9) ? static_cast<quint8>(frame[8]) : 0;
                const QString name = (code >= 1 && code <= 4) ? QString::fromUtf8(names[code])
                                                              : QStringLiteral("未知异常");
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器失败：从站异常应答：%1（异常码 %2）")
                                                .arg(name).arg(code));
            }else if(frame == m_lastReq){
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器成功（回显校验通过）：%1").arg(rxHex));
            }else{
                ui->txtlog->appendPlainText(QStringLiteral("写寄存器失败：回显与请求不一致：%1").arg(rxHex));
            }
            ui->lbTcpState->setText(QStringLiteral("已连接"));

            m_pollTimer->start();   // 写事务结束，恢复轮询
            pollRegisters();        // 立刻读一次，让表格马上看到新值
            continue;
        }
        // 读应答 0x03 / 异常 0x83：事务号取本次请求 m_lastReq 的前两字节
        const auto reqTransId = (m_lastReq.size() >=2 )?ByteOrder::readBig16(m_lastReq,0):0;

        const auto res = ModbusTcp::parseReadHoldingResponse(frame,reqTransId,1,4);

        m_respTimer->stop();
        m_retryCount = 0;

        if (!res.ok) {
            ui->txtlog->appendPlainText(QStringLiteral("解析失败：%1").arg(res.error));
            continue;
        }

        for (int i = 0; i < res.values.size() && i < ui->tablePoints->rowCount(); ++i) {
            const PointDef &p = m_points.at(i);
            const double eng = res.values.at(i) * p.scale;
            if (QTableWidgetItem *it = ui->tablePoints->item(i, 2))
                it->setText(QString::number(eng, 'f', p.decimals));
        }
        ui->lbTcpState->setText(QStringLiteral("已连接"));

    }
}
