#ifndef BYTEORDER_H
#define BYTEORDER_H

#include <QByteArray>
#include <QtGlobal>

// 字节序转换小工具（纯函数，不依赖串口、网络和界面）
//
// Modbus 规定：
//   地址、数量、寄存器值等 16 位字段 → 大端（高字节在前）
//   RTU 的 CRC16                    → 小端（低字节在前）
// x86 电脑内存本身是小端，所以不能直接把 quint16 塞进字节流，统一走这里的函数。
namespace ByteOrder {

// 把 value 按“大端（高字节在前）”追加 2 字节到 buf 末尾。
// 例：value = 0x00C8 → 追加 00 C8；value = 0x03E8 → 追加 03 E8。
void appendBig16(QByteArray &buf, quint16 value);

// 把 value 按“小端（低字节在前）”追加 2 字节到 buf 末尾。
// 例：value = 0x9CD9 → 追加 D9 9C。RTU 的 CRC 用这个。
void appendLittle16(QByteArray &buf, quint16 value);

// 从 buf 的 offset 位置起，按“大端”读出 2 字节还原成一个 quint16。
// 例：buf[offset..offset+1] = 00 C8 → 返回 0x00C8。
// 调用方保证 offset + 2 <= buf.size()。
quint16 readBig16(const QByteArray &buf, int offset);

// 从 buf 的 offset 位置起，按“小端”读出 2 字节还原成一个 quint16。
// 例：buf[offset..offset+1] = D9 9C → 返回 0x9CD9。RTU 比较 CRC 时用这个。
quint16 readLittle16(const QByteArray &buf, int offset);

}

#endif // BYTEORDER_H