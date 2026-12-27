cmake_minimum_required(VERSION 3.19)
project(scada-repro LANGUAGES CXX)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets SerialPort Network)

qt_standard_project_setup()
set(CMAKE_AUTORCC ON)   # 开启资源文件(.qrc)自动编译

qt_add_executable(scada-repro
    WIN32 MACOSX_BUNDLE
    main.cpp
    mainwindow.cpp
    mainwindow.h
    mainwindow.ui
    resource.qrc
    modbus/modbusrtu.h modbus/modbusrtu.cpp
    model/pointdef.h model/pointdef.cpp
    modbus/modbustcp.h modbus/modbustcp.cpp
    modbus/byteorder.h modbus/byteorder.cpp
)

target_link_libraries(scada-repro
    PRIVATE
        Qt::Core
        Qt::Widgets
        Qt::SerialPort
        Qt::Network
)

include(GNUInstallDirs)

install(TARGETS scada-repro
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_app_script(
    TARGET scada-repro
    OUTPUT_SCRIPT deploy_script
    NO_UNSUPPORTED_PLATFORM_ERROR
)
install(SCRIPT ${deploy_script})
