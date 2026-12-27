#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSerialPort>
#include <QTimer>
#include "model/pointdef.h"
#include <QTcpSocket>


QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private:
    void refreshPorts();
    void toggleSerial();
    void onSerialReadyRead();
    void sendData();
    void onWriteClicked();
    void pollRegisters();
    void sendReadRequest();
    void onResponseTimeout();
    void onTcpConnectClicked();
    void onTcpConnected();
    void onTcpDisconnected();
    void onTcpError(QAbstractSocket::SocketError socketError);
    void onTcpReadyRead();


    Ui::MainWindow *ui;
    //定时器
    QSerialPort *m_serial = nullptr;
    QTimer *m_pollTimer = nullptr;

    QTimer *m_respTimer = nullptr;
    int m_retryCount = 0;      // 本轮已重发次数
    QByteArray m_lastReq;      // 最近一次发的请求帧（重发用）
    //缓存buffer
    QByteArray m_rxBuffer;

    QVector<PointDef> m_points;

    //Tcp User
    QTcpSocket *m_tcp = nullptr;
    quint16 m_tcpTransId = 0;


};
#endif // MAINWINDOW_H
