# Modbus_project（scada-repro）

基于 Qt6 的 Modbus RTU 上位机监控小工具（开发中）。

## 功能

- 串口扫描与刷新（`QSerialPortInfo`），波特率支持 9600 / 19200 / 38400 / 57600 / 115200，串口参数固定 8N1、无流控
- 串口打开 / 关闭，界面显示连接状态
- 手动发送十六进制数据（如 `01 03 00 00 00 04`），收发日志带时间戳、十六进制显示
- 监控点表：4 个保持寄存器（地址 0~3）——温度(℃)、压力(MPa)、状态、报警码
- Modbus RTU 协议层：
  - CRC16（初值 `0xFFFF`，多项式 `0xA001`，低字节在前）
  - 构造 0x03 读保持寄存器请求帧（从站 1，起始地址 0，数量 4）

## 环境要求

- Qt 6.5+（需要 Core、Widgets、SerialPort 模块）
- CMake 3.19+
- 开发环境：Qt 6.9.2 + MinGW 64-bit

## 构建

Qt Creator 直接打开 `CMakeLists.txt` 即可；命令行方式：

```powershell
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=<Qt安装路径>/6.9.2/mingw_64
cmake --build build
```

## 目录结构

```
.
├── CMakeLists.txt
├── main.cpp
├── mainwindow.h / .cpp / .ui   # 主界面、串口收发、轮询逻辑
├── modbus/
│   ├── modbusrtu.h
│   └── modbusrtu.cpp           # CRC16 与 0x03 请求帧构造
├── resource.qrc
└── source/cuiruonilan.png      # 窗口图标
```

## 进度

- [x] 串口扫描、打开/关闭、手动收发、收发日志
- [x] Modbus RTU CRC16 与读保持寄存器请求帧构造
- [ ] 响应帧解析（校验 CRC、拆分寄存器值）并回填点表
- [ ] 启动/停止定时轮询（`m_pollTimer` 已连接信号，暂未启动）及周期配置
- [ ] 写寄存器等其它功能码
