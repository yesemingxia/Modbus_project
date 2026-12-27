#ifndef MODBUSTCP_H
#define MODBUSTCP_H

#include <QByteArray>
#include<QtGlobal>
#include <QString>
#include <QVector>


// [0..1] 事务号   [2..3] 协议标识=0000   [4..5] 长度Length   [6] 单元标识   [7] 功能码   [8] 字节数/异常码   [9..] 数据
//   └──────────── MBAP 头 7 字节 ────────────────────────────────────────────┘└──────── PDU ────────┘



namespace ModbusTcp{

    // 解析“读保持寄存器”应答帧的结果（和 ModbusRtu::ReadHoldingResult 同样结构，TCP 单独一份）
    struct ReadHoldingResult {
        bool ok = false;
        QVector<quint16> values;   // 每个保持寄存器一个值（大端拼出来的 16 位）
        QString error;             // 失败原因，可直接显示
    };


    // 组“读保持寄存器”请求帧：MBAP 头(7B) + PDU，没有 CRC
    // 例：buildReadHoldingRequest(1, 1, 0, 4) → 00 01 00 00 00 06 01 03 00 00 00 04
    QByteArray buildReadHoldingRequest(quint16 transId, quint8 unitId, quint16 startAddr, quint16 count);

    // frame 必须是按 MBAP 的 Length 切好的完整一帧（TCP 没有 CRC，不查 CRC）
    // transId、unitId、count 传请求时用的值，用来核对是不是这次请求的应答
    ReadHoldingResult parseReadHoldingResponse(const QByteArray &frame, quint16 transId, quint8 unitId, quint16 count);

    // 组“写单个保持寄存器”请求帧（0x06）：MBAP 头(7B) + PDU，没有 CRC
    // 例：buildWriteSingleRequest(1, 1, 1, 200) → 00 01 00 00 00 06 01 06 00 01 00 C8
    QByteArray buildWriteSingleRequest(quint16 transId, quint8 unitId, quint16 addr, quint16 value);


}

#endif // MODBUSTCP_H
