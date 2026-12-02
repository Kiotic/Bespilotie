#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QColor>
#include <QHash>
#include <QMap>
#include <QElapsedTimer>

#include "flightstatemachine.h"
#include "linkmonitor.h"

class MyProtocolManager;
class TelemetryModel;
class CommandTracker;
class UavSimulator;
class StateDiagramWidget;
class QTimer;
class QLabel;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onStartLinkClicked();
    void onStopLinkClicked();
    void onArmClicked();
    void onTakeoffClicked();
    void onLandClicked();
    void onStopClicked();
    void onResetClicked();

    void onModeChanged(FlightMode mode);
    void onTransitionRejected(FlightMode from, FlightMode to, const QString &reason);
    void onLinkStateChanged(LinkState state);

    void onTelemetryChanged(quint8 sysid, double lat, double lon, double altitude,
                            double gnssAltitude, double verticalSpeed);
    void onTelemetryRejected(quint8 sysid, const QString &reason, quint64 total);
    void onConsistencyChanged(quint8 sysid, bool consistent, double difference);
    void onQuarantineChanged(quint8 sysid, bool active, const QString &reason);
    void onFaultDetected(quint8 sysid, const QString &reason);
    void onUavStatusChanged(quint8 sysid, bool healthy);

    void onPacketReceived(quint64 received, quint64 lost);
    void onPacketError(quint64 errors, const QString &reason);
    void onNewerVersionPacket(int version, int extraBytes, quint64 count);
    void onSimulatorPacketSent(quint16 seq, quint16 checksum, quint8 msgid);
    void onFrameChecked(quint16 seq, quint16 checksum, quint8 msgid);

    void onCommandTransmitted(int command, double parameter, quint16 seq);
    void onCommandResend(int command);
    void onCommandConfirmed(int command);
    void onCommandTimedOut(int command, const QString &reason);
    void onAckReceived(int command, bool accepted);
    void onSimulatorCommand(int command, double parameter, bool delivered, bool accepted);
    void onSimulatorRunningChanged(bool running);
    void refreshCounters();

private:
    void setupConnections();
    bool confirmIfDegraded(const QString &commandName);
    void updateCommandButtons();
    void addLog(const QString &severity, quint8 sysid, const QString &text);
    void addCommandRecord(const QString &text, const QColor &color);
    void setPill(QLabel *label, const QString &text, const QColor &background, const QColor &foreground = Qt::white);
    void setStatus(const QString &text, const QColor &color);

    Ui::MainWindow *ui = nullptr;

    MyProtocolManager *m_protocol = nullptr;
    TelemetryModel *m_model = nullptr;
    FlightStateMachine *m_stateMachine = nullptr;
    LinkMonitor *m_linkMonitor = nullptr;
    CommandTracker *m_tracker = nullptr;
    UavSimulator *m_simulator = nullptr;
    StateDiagramWidget *m_diagram = nullptr;

    QTimer *m_linkTimer = nullptr;
    QTimer *m_trackerTimer = nullptr;
    QTimer *m_refreshTimer = nullptr;

    QHash<quint16, quint16> m_simulatorChecksums;
    QMap<QString, QElapsedTimer> m_errorLogThrottle;
    quint8 m_lastSysid = 1;
    bool m_linkLossDialogShown = false;
    bool m_versionLogged = false;
    bool m_everConnected = false;
};

#endif
