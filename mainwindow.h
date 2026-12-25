#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QSerialPort>
#include <QTimer>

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
    void pollRegisters();

    Ui::MainWindow *ui;
    QSerialPort *m_serial = nullptr;
    QTimer *m_pollTimer = nullptr;
};
#endif // MAINWINDOW_H
