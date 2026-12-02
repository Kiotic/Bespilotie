#include <QApplication>
#include <QCommandLineParser>

#include "mainwindow.h"
#include "emulatorwindow.h"
#include "subscriberwindow.h"

static const char *kStyleSheet = R"(
QWidget { background: #0b0f19; color: #e2e8f5; font-size: 13px; }
QGroupBox { background: #141b2a; border: 1px solid #252f45; border-radius: 12px;
            margin-top: 16px; padding: 14px 10px 10px 10px; font-weight: bold; }
QGroupBox::title { subcontrol-origin: margin; left: 14px; padding: 0 6px; color: #8492af; }
QGroupBox QLabel { background: transparent; }
QLabel#labelTitle { font-size: 22px; font-weight: 900; color: #3ad0ff; letter-spacing: 2px; }
QLabel#labelSubtitle { color: #8492af; padding-left: 10px; }
QLabel#labelQuality { font-size: 15px; padding: 0 12px; }
QLabel#labelFilteredAltitude, QLabel#labelRmsRaw, QLabel#labelRmsExp,
QLabel#labelRmsKalman, QLabel#labelRmsComp {
    font-family: Consolas, "DejaVu Sans Mono", monospace; font-size: 15px; font-weight: bold; }
QLabel#labelRmsExp { color: #ffc448; }
QLabel#labelRmsKalman { color: #3ee089; }
QLabel#labelRmsComp { color: #b18cff; }
QLabel#labelFilteredAltitude { color: #3ad0ff; }
QPushButton { background: #1c2539; border: 1px solid #2f3b57; border-radius: 9px;
              padding: 7px 12px; font-weight: bold; }
QPushButton:hover { background: #26324d; border-color: #3ad0ff; }
QPushButton:disabled { color: #4d5a78; background: #121826; border-color: #1c2539; }
QPushButton#btnStartLink { background: #1677ff; border: none; }
QPushButton#btnTakeoff { background: #17643f; border: none; }
QPushButton#btnLand { background: #8a5a12; border: none; }
QPushButton[running="true"] { background: #d83a4f; border: none; }
QComboBox, QSpinBox, QDoubleSpinBox { background: #1c2539; border: 1px solid #2f3b57;
              border-radius: 8px; padding: 4px 8px; font-weight: bold; }
QComboBox QAbstractItemView { background: #1c2539; selection-background-color: #1677ff; }
QTableWidget { background: #10182a; border: none; gridline-color: #252f45; }
QHeaderView::section { background: #1c2539; color: #8492af; border: none; padding: 6px; font-weight: bold; }
QListWidget { background: #070a12; border: none; border-radius: 8px;
              font-family: Consolas, "DejaVu Sans Mono", monospace; font-size: 12px; }
QGraphicsView { border: none; border-radius: 8px; }
QStatusBar { color: #ff5c6c; }
)";

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyleSheet(kStyleSheet);

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption emulatorOption("emulator", "Запустить только эмулятор БПЛА");
    const QCommandLineOption subscriberOption("subscriber", "Запустить внешний клиент-подписчик");
    const QCommandLineOption sysidOption("sysid", "System ID эмулятора", "id", "1");
    const QCommandLineOption portOption("port", "Локальный порт эмулятора", "port", "0");
    const QCommandLineOption targetOption("target-port", "Порт НСУ", "port", "14540");
    parser.addOptions({emulatorOption, subscriberOption, sysidOption, portOption, targetOption});
    parser.process(app);

    if (parser.isSet(emulatorOption)) {
        const int sysid = qBound(1, parser.value(sysidOption).toInt(), 250);
        int port = parser.value(portOption).toInt();
        if (port <= 0) {
            port = 14560 + sysid;
        }
        auto *window = new EmulatorWindow(static_cast<quint8>(sysid), static_cast<quint16>(port),
                                          static_cast<quint16>(parser.value(targetOption).toInt()));
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->show();
        return app.exec();
    }

    if (parser.isSet(subscriberOption)) {
        auto *window = new SubscriberWindow();
        window->setAttribute(Qt::WA_DeleteOnClose);
        window->show();
        return app.exec();
    }

    MainWindow window;
    window.showMaximized();
    return app.exec();
}
