#include "modbusrtu.h"
#include "byteorder.h"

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
        ByteOrder::appendBig16(f, startAddr);   // 起始地址 大端
        ByteOrder::appendBig16(f, count);       // 数量 大端
        const quint16 crc = crc16(f);
        ByteOrder::appendLittle16(f, crc);      // CRC 低字节在前
        return f;
    }

    //01 03 08 00 FA 03 E8 00 01 00 00 FE 3C
    //地址 功能 字节数  250  1000  1 0  CRC
    ReadHoldingResult parseReadHoldingResponse(const QByteArray &frame, quint8 slave, quint16 count){
        ReadHoldingResult r;

        if(frame.size() < 5){
            r.error = QStringLiteral("帧长度有问题");
            return r;
        }
        // 1) 先校验 CRC（最后两字节，低字节在前）
        const quint16 calc = crc16(frame.left(frame.size() - 2));

        const quint16 recv = ByteOrder::readLittle16(frame, frame.size() - 2);

        if(calc != recv){
            r.error = QStringLiteral("CRC校验失败");
            return r;
        }


        // 2) 从站地址、功能码
        if(quint8(frame[0]) != slave){
            r.error = QStringLiteral("从站地址不符");
            return r;
        }
        const quint8 func = quint8(frame[1]);
        if(func == (0x80 | 0x03)){
            static const char *names[] = {"", "非法功能", "非法数据地址", "非法数据值", "从站设备故障"};
            const quint8 code = quint8(frame[2]);
            const QString name = (code >= 1 && code <= 4) ? QString::fromUtf8(names[code])
                                                          : QStringLiteral("未知异常");
            r.error = QStringLiteral("从站异常应答：%1（异常码 %2）").arg(name).arg(code);
            return r;
        }
        if(func != 0x03){
            r.error = QStringLiteral("功能码不是 0x03");
            return r;
        }


        // 3) 字节数与总长度
        const quint8 bytecount = quint8(frame[2]);
        if(bytecount != count*2){
            r.error = QStringLiteral("字节数不符：期望 %1，实际 %2").arg(count * 2).arg(bytecount);
            return r;
        }
        if(frame.size() != 3 + bytecount + 2){
            r.error = QStringLiteral("帧长度不符");
            return r;
        }

        // 4) 每 2 字节大端拼一个寄存器值
        r.values.reserve(count);
        for (int i = 0; i < count; ++i) {
            const quint16 v = ByteOrder::readBig16(frame, 3 + 2 * i);
            r.values.append(v);
        }
        r.ok = true;
        return r;
    }

    QByteArray buildWriteSingleRequest(quint8 slave, quint16 addr, quint16 value)
    {
        QByteArray f;
        f.reserve(8);
        f.append(static_cast<char>(slave));            // 从站地址
        f.append(static_cast<char>(0x06));             // 功能码
        ByteOrder::appendBig16(f, addr);               // 寄存器地址 大端
        ByteOrder::appendBig16(f, value);              // 写入值 大端
        const quint16 crc = crc16(f);
        ByteOrder::appendLittle16(f, crc);             // CRC 低字节在前
        return f;

    }

}
