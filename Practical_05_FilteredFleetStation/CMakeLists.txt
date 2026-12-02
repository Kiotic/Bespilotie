cmake_minimum_required(VERSION 3.16)
project(Practical_05_FilteredFleetStation LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
if(MSVC)
    add_compile_options(/utf-8)
endif()

find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets Network Charts)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets Network Charts)
find_package(Qt${QT_VERSION_MAJOR} QUIET COMPONENTS Mqtt)

add_executable(Practical_05_FilteredFleetStation
    main.cpp
    mainwindow.h mainwindow.cpp mainwindow.ui
    mavlinkmanager.h mavlinkmanager.cpp
    telemetrymodel.h telemetrymodel.cpp
    uavsimulator.h uavsimulator.cpp
    mavlinkmessageparser.h mavlinkmessageparser.cpp
    altitudefilter.h altitudefilter.cpp
    complementaryfilter.h complementaryfilter.cpp
    kalmanfilter1d.h kalmanfilter1d.cpp
    fleetregistry.h fleetregistry.cpp
    telemetryhub.h telemetryhub.cpp
    flightlogger.h flightlogger.cpp
    mapprovider.h osmtileprovider.cpp
    telemetrypublisher.h telemetrypublisher.cpp
    telemetrysubscriber.h telemetrysubscriber.cpp
    emulatorwindow.h emulatorwindow.cpp
    subscriberwindow.h subscriberwindow.cpp
)

target_link_libraries(Practical_05_FilteredFleetStation PRIVATE
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::Charts)

if(Qt${QT_VERSION_MAJOR}Mqtt_FOUND)
    target_link_libraries(Practical_05_FilteredFleetStation PRIVATE Qt${QT_VERSION_MAJOR}::Mqtt)
    target_compile_definitions(Practical_05_FilteredFleetStation PRIVATE HAVE_QT_MQTT)
    message(STATUS "Qt MQTT найден: публикация через брокер localhost:1883")
else()
    message(STATUS "Qt MQTT не найден: учебная публикация через QUdpSocket")
endif()
