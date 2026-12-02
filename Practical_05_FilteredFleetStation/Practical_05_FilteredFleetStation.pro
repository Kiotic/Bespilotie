QT += widgets network charts
CONFIG += c++17
TARGET = Practical_05_FilteredFleetStation

qtHaveModule(mqtt) {
    QT += mqtt
    DEFINES += HAVE_QT_MQTT
}
msvc: QMAKE_CXXFLAGS += /utf-8

SOURCES += main.cpp \
           mainwindow.cpp \
           mavlinkmanager.cpp \
           telemetrymodel.cpp \
           uavsimulator.cpp \
           mavlinkmessageparser.cpp \
           altitudefilter.cpp \
           complementaryfilter.cpp \
           kalmanfilter1d.cpp \
           fleetregistry.cpp \
           telemetryhub.cpp \
           flightlogger.cpp \
           osmtileprovider.cpp \
           telemetrypublisher.cpp \
           telemetrysubscriber.cpp \
           emulatorwindow.cpp \
           subscriberwindow.cpp

HEADERS += mainwindow.h \
           mavlinkmanager.h \
           telemetrymodel.h \
           uavsimulator.h \
           mavlinkmessageparser.h \
           altitudefilter.h \
           complementaryfilter.h \
           kalmanfilter1d.h \
           fleetregistry.h \
           telemetryhub.h \
           flightlogger.h \
           mapprovider.h \
           telemetrypublisher.h \
           telemetrysubscriber.h \
           emulatorwindow.h \
           subscriberwindow.h

FORMS += mainwindow.ui
