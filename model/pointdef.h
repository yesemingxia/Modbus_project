#ifndef POINTDEF_H
#define POINTDEF_H

#include <QString>
#include <QVector>
#include <QtGlobal>

// 一个监控点的定义：只描述“是什么、怎么显示”，不依赖界面和串口

struct PointDef{
    quint16 addr = 0;        // 保持寄存器协议地址（0 基，对应工程地址 40001）
    QString name;            // 测点名称
    QString unit;            // 单位
    double scale = 1.0;      // 缩放系数：工程值 = 原始值 × scale
    int decimals = 0;        // 显示小数位
};

// 项目默认点表：4 个保持寄存器（地址 0~3）
QVector<PointDef> defaultPointTable();

#endif // POINTDEF_H
