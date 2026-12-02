#include <QApplication>
#include "mainwindow.h"

static const char *kStyleSheet = R"(
QWidget { background: #0b0f19; color: #e2e8f5; font-size: 13px; }
QGroupBox { background: #141b2a; border: 1px solid #252f45; border-radius: 12px;
            margin-top: 16px; padding: 14px 10px 10px 10px; font-weight: bold; }
QGroupBox::title { subcontrol-origin: margin; left: 14px; padding: 0 6px; color: #8492af; }
QGroupBox QLabel, QGroupBox QCheckBox { background: transparent; }
QLabel#labelTitle { font-size: 22px; font-weight: 900; color: #3ad0ff; letter-spacing: 2px; }
QLabel#labelSubtitle { color: #8492af; padding-left: 10px; }
QLabel#labelLatitude, QLabel#labelLongitude, QLabel#labelAltitude, QLabel#labelGnssAltitude,
QLabel#labelAltDiff, QLabel#labelVerticalSpeed, QLabel#labelCrcSim, QLabel#labelCrcGcs {
    font-family: Consolas, "DejaVu Sans Mono", monospace; font-size: 14px; font-weight: bold; }
QLabel#labelAltitude { color: #3ad0ff; }
QLabel#labelCommandStatus { font-size: 14px; }
QPushButton { background: #1c2539; border: 1px solid #2f3b57; border-radius: 9px;
              padding: 7px 12px; font-weight: bold; }
QPushButton:hover { background: #26324d; border-color: #3ad0ff; }
QPushButton:disabled { color: #4d5a78; background: #121826; border-color: #1c2539; }
QPushButton#btnStartLink, QPushButton#btnSimStart { background: #1677ff; border: none; }
QPushButton#btnArm { background: #8a6a1e; border: none; }
QPushButton#btnTakeoff { background: #17643f; border: none; }
QPushButton#btnLand { background: #8a5a12; border: none; }
QPushButton#btnStop { background: #5a2d82; border: none; }
QPushButton#btnCorruptCoords, QPushButton#btnCorruptCoords3, QPushButton#btnAltitudeJump,
QPushButton#btnCorruptPacket, QPushButton#btnSkipPackets { background: #3a1d27; border: 1px solid #ff5c6c; }
QPushButton:disabled { color: #4d5a78; background: #121826; border: 1px solid #1c2539; }
QSpinBox, QDoubleSpinBox { background: #1c2539; border: 1px solid #2f3b57; border-radius: 8px;
                           padding: 4px 8px; font-weight: bold; }
QListWidget { background: #070a12; border: none; border-radius: 8px;
              font-family: Consolas, "DejaVu Sans Mono", monospace; font-size: 12px; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 4px; border: 1px solid #3a4766; background: #10182a; }
QCheckBox::indicator:checked { background: #3ad0ff; border-color: #3ad0ff; }
QStatusBar { color: #ff5c6c; }
)";

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyleSheet(kStyleSheet);

    MainWindow window;
    window.showMaximized();

    return app.exec();
}
