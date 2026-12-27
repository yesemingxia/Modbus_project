#include "pointdef.h"

QVector<PointDef> defaultPointTable()
{
    return {
            {0, QStringLiteral("温度"), QStringLiteral("℃"), 0.1,  1},
            {1, QStringLiteral("压力"), QStringLiteral("MPa"), 0.01, 2},
            {2, QStringLiteral("状态"), QString(),            1.0,  0},
            {3, QStringLiteral("报警码"), QString(),          1.0,  0},
            };
}
