#ifndef MODBUSRTU_H
#define MODBUSRTU_H

#include <QByteArray>
#include <QtGlobal>


namespace ModbusRtu{

// Modbus CRC16：初值 0xFFFF，多项式 0xA001（0x8005 反转）
quint16 crc16(const QByteArray &data);

// 组“读保持寄存器”请求帧（功能码 0x03）
QByteArray buildReadHoldingRequest(quint8 slave, quint16 startAddr, quint16 count);


}

#endif // MODBUSRTU_H
