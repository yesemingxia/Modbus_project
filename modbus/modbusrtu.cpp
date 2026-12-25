#include "modbusrtu.h"

namespace ModbusRtu{
    quint16 crc16(const QByteArray &data){
        quint16 crc = 0xFFFF;
        for (char c : data) {
            crc ^= static_cast<quint8>(c);
            for (int i = 0; i < 8; ++i)
                crc = (crc & 0x0001) ? static_cast<quint16>((crc >> 1) ^ 0xA001)
                                     : static_cast<quint16>(crc >> 1);
        }
        return crc;

    }

    QByteArray buildReadHoldingRequest(quint8 slave, quint16 startAddr, quint16 count){
        QByteArray f;
        f.reserve(8);
        f.append(static_cast<char>(slave));
        f.append(static_cast<char>(0x03));
        f.append(static_cast<char>(startAddr >> 8));
        f.append(static_cast<char>(startAddr & 0xFF));
        f.append(static_cast<char>(count >> 8));
        f.append(static_cast<char>(count & 0xFF));
        const quint16 crc = crc16(f);
        f.append(static_cast<char>(crc & 0xFF));   // CRC 低字节在前
        f.append(static_cast<char>(crc >> 8));
        return f;
    }

}
