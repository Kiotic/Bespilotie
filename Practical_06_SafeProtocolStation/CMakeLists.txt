cmake_minimum_required(VERSION 3.16)
project(Practical_06_SafeProtocolStation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network)

add_executable(Practical_06_SafeProtocolStation
    main.cpp
    mainwindow.h mainwindow.cpp mainwindow.ui
    myprotocolmanager.h myprotocolmanager.cpp
    telemetrymodel.h telemetrymodel.cpp
    uavsimulator.h uavsimulator.cpp
    flightstatemachine.h flightstatemachine.cpp
    telemetryvalidator.h telemetryvalidator.cpp
    linkmonitor.h linkmonitor.cpp
    commandtracker.h commandtracker.cpp
    protocolheader.h
    myprotocolparser.h myprotocolparser.cpp
    statediagramwidget.h statediagramwidget.cpp
)

target_link_libraries(Practical_06_SafeProtocolStation PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network)
