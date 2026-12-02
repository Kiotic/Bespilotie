QT += widgets network
CONFIG += c++17
TARGET = Practical_06_SafeProtocolStation
msvc: QMAKE_CXXFLAGS += /utf-8

SOURCES += main.cpp \
           mainwindow.cpp \
           myprotocolmanager.cpp \
           telemetrymodel.cpp \
           uavsimulator.cpp \
           flightstatemachine.cpp \
           telemetryvalidator.cpp \
           linkmonitor.cpp \
           commandtracker.cpp \
           myprotocolparser.cpp \
           statediagramwidget.cpp

HEADERS += mainwindow.h \
           myprotocolmanager.h \
           telemetrymodel.h \
           uavsimulator.h \
           flightstatemachine.h \
           telemetryvalidator.h \
           linkmonitor.h \
           commandtracker.h \
           protocolheader.h \
           myprotocolparser.h \
           statediagramwidget.h

FORMS += mainwindow.ui
