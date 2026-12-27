#ifndef MODBUSRTU_H
#define MODBUSRTU_H

#include <QByteArray>
#include <QtGlobal>
#include <QVector>
#include <QString>

namespace ModbusRtu{

// Modbus CRC16：初值 0xFFFF，多项式 0xA001（0x8005 反转）
quint16 crc16(const QByteArray &data);

// 组“读保持寄存器”请求帧（功能码 0x03）
QByteArray buildReadHoldingRequest(quint8 slave, quint16 startAddr, quint16 count);


struct ReadHoldingResult {
    bool ok = false;
    QVector<quint16> values;   // 每个保持寄存器一个值（大端拼出来的 16 位）
    QString error;             // 失败原因，可直接显示
};

ReadHoldingResult parseReadHoldingResponse(const QByteArray &frame, quint8 slave, quint16 count);

// 组“写单个保持寄存器”请求帧（功能码 0x06）：地址(2B) + 写入值(2B) + CRC
QByteArray buildWriteSingleRequest(quint8 slave, quint16 addr, quint16 value);


}

#endif // MODBUSRTU_H
