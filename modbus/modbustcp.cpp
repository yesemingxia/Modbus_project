#include "modbustcp.h"
#include "modbusrtu.h"
#include "byteorder.h"


QByteArray ModbusTcp::buildReadHoldingRequest(quint16 transId, quint8 unitId, quint16 startAddr, quint16 count)
{
    // PDU 与 RTU 完全相同：RTU 帧 [地址][功能码 数据...][CRC2] 去掉首字节地址和末 2 字节 CRC 即 PDU
    const auto pdu = ModbusRtu::buildReadHoldingRequest(unitId,startAddr,count).mid(1,5);

    const auto length = static_cast<quint16>(1+pdu.size());

    QByteArray f;
    f.reserve(7 + pdu.size());
    ByteOrder::appendBig16(f, transId);             // 事务号 大端
    f.append(static_cast<char>(0x00));              // 协议标识 0x0000 = Modbus
    f.append(static_cast<char>(0x00));
    ByteOrder::appendBig16(f, length);              // 长度 大端
    f.append(static_cast<char>(unitId));            // 单元标识（相当于 RTU 的从站地址）
    f.append(pdu);                                  // PDU 原样接后面
    return f;


}

ModbusTcp::ReadHoldingResult ModbusTcp::parseReadHoldingResponse(const QByteArray &frame, quint16 transId, quint8 unitId, quint16 count)
{
    ReadHoldingResult r;

    // 最小帧：MBAP(7) + 功能码(1) = 8 字节
    if (frame.size() < 8) {
        r.error = QStringLiteral("帧长度有问题");
        return r;
    }

    // 1) 核对 MBAP 头：事务号(0..1)、协议标识(2..3)、长度(4..5)、单元标识(6)
    const auto recvTransId = ByteOrder::readBig16(frame,0);
    if(recvTransId != transId){
        r.error = QStringLiteral("事务号不符：期望 %1，实际 %2").arg(transId).arg(recvTransId);
        return r;
    }

    const auto protocolId = ByteOrder::readBig16(frame,2);
    if(protocolId !=0){
        r.error = QStringLiteral("协议标识不是 0x0000：%1").arg(protocolId);
        return r;
    }
    // Length 的定义：Length 字段后面的字节数 = 单元标识(1) + PDU
    // 整帧 = 事务号2 + 协议2 + 长度2 + Length，所以 Length 应等于 frame.size() - 6

    const quint16 lengthField = ByteOrder::readBig16(frame, 4);
    if (lengthField != static_cast<quint16>(frame.size() - 6)) {
        r.error = QStringLiteral("长度字段不符：Length=%1，实际后面还有 %2 字节")
                      .arg(lengthField).arg(frame.size() - 6);
        return r;
    }

    const auto recvUnitId =static_cast<quint8>(frame[6]);
    if(recvUnitId != unitId){
        r.error = QStringLiteral("单元标识不符：期望 %1，实际 %2").arg(unitId).arg(recvUnitId);
        return r;
    }

    const auto func =static_cast<quint8>(frame[7]);
    // 出错处理
    if(func ==(0x80 | 0x03)){
        if(frame.size()<9){
            r.error = QStringLiteral("帧长度有问题");
            return r;
        }
        static const char *names[] = {"", "非法功能", "非法数据地址", "非法数据值", "从站设备故障"};
        const quint8 code = static_cast<quint8>(frame[8]);
        const QString name = (code >= 1 && code <= 4) ? QString::fromUtf8(names[code])
                                                      : QStringLiteral("未知异常");
        r.error = QStringLiteral("从站异常应答：%1（异常码 %2）").arg(name).arg(code);
        return r;
    }

    if(func != 0x03){
        r.error = QStringLiteral("功能码不是03");
        return r;
    }

    if(frame.size()<9){
        r.error = QStringLiteral("帧长度有问题");
        return r;
    }

    const auto bytecount = static_cast<quint8>(frame[8]);
    if(bytecount != count *2){
        r.error = QStringLiteral("字节数不符：期望 %1，实际 %2").arg(count * 2).arg(bytecount);
        return r;
    }

    //校验帧合理
    if(frame.size() != 9+bytecount){
        r.error = QStringLiteral("帧长度不符");
        return r;
    }

    r.values.reserve(count);
    for(int i=0;i<count;i++)
        r.values.append(ByteOrder::readBig16(frame,9+2*i));
    //这里 别忘记
    r.ok = true;
    return r;
}

QByteArray ModbusTcp::buildWriteSingleRequest(quint16 transId, quint8 unitId, quint16 addr, quint16 value)
{
    //先构建一个pud 验证收到的合法性 PDU 与 RTU 的 0x06 帧相同：去掉首字节地址和末 2 字节 CRC，剩 5 字节 PDU
    const auto pdu =ModbusRtu::buildWriteSingleRequest(unitId,addr,value).mid(1,5);

    const auto length = static_cast<quint16>(1+pdu.size());

    QByteArray f;
    f.reserve(7 + pdu.size());
    ByteOrder::appendBig16(f, transId);      // 事务号 大端
    f.append(static_cast<char>(0x00));       // 协议标识 0x0000
    f.append(static_cast<char>(0x00));
    ByteOrder::appendBig16(f, length);       // 长度 = 00 06
    f.append(static_cast<char>(unitId));     // 单元标识
    f.append(pdu);                           // PDU 原样接后面
    return f;

}
