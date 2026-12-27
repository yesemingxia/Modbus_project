#include "byteorder.h"
#include <QtEndian>

// 为什么用 Qt 的 <QtEndian> 而不是自己写 (value >> 8)、(value & 0xFF)？
// QtEndian 会根据“当前机器”的字节序自动处理：
//   - 小端机器（x86）上，qToBigEndian 会把高低字节对调；
//   - 大端机器上，qToBigEndian 什么都不做。
// 同一份代码换到任何架构的机器上，发出去的字节序都一样，也不用担心先移高位还是低位写错。

namespace ByteOrder {

void appendBig16(QByteArray &buf, quint16 value)
{
    // char 数组 2 字节，qToBigEndian 把 value 按大端写进去（下标 0 是高字节）：
    //   value = 0x00C8 → bytes[0] = 0x00, bytes[1] = 0xC8
    //   value = 0x03E8 → bytes[0] = 0x03, bytes[1] = 0xE8
    // 再把这两个字节原样接到 QByteArray 末尾。
    char bytes[2];
    qToBigEndian(value, bytes);
    buf.append(bytes, 2);
}

void appendLittle16(QByteArray &buf, quint16 value)
{
    // 小端：低字节在前。value = 0x9CD9 → bytes[0] = 0xD9, bytes[1] = 0x9C
    char bytes[2];
    qToLittleEndian(value, bytes);
    buf.append(bytes, 2);
}

quint16 readBig16(const QByteArray &buf, int offset)
{
    // 让 Qt 从 buf[offset] 开始的 2 个字节按大端解释成 quint16：
    //   字节 00 C8 → 0x00C8；字节 03 E8 → 0x03E8
    // 注意 <quint16> 模板参数必须写：形参是 const void*，编译器无法推导要读几位、返回什么类型。
    // 前提：offset + 2 <= buf.size()，Debug 下用断言早点暴露越界。
    Q_ASSERT(offset >= 0 && offset + 2 <= buf.size());
    return qFromBigEndian<quint16>(buf.constData() + offset);
}

quint16 readLittle16(const QByteArray &buf, int offset)
{
    // 小端读：字节 D9 9C → 0x9CD9
    Q_ASSERT(offset >= 0 && offset + 2 <= buf.size());
    return qFromLittleEndian<quint16>(buf.constData() + offset);
}

}