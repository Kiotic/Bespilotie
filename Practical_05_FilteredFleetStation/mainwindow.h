#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMap>
#include <QVector>
#include <QColor>
#include <QElapsedTimer>
#include <memory>

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QtCharts/QValueAxis>
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
QT_CHARTS_USE_NAMESPACE
#endif

class TelemetryModel;
class MavlinkManager;
class UavSimulator;
class FleetRegistry;
class TelemetryHub;
class FlightLogger;
class TelemetryPublisher;
class TelemetrySubscriber;
class MapProvider;
class OfflineTileProvider;
class NetworkTileProvider;
class QTimer;
class QLabel;
class QPushButton;
class QSpinBox;
class QGraphicsScene;
class QGraphicsEllipseItem;
class QGraphicsPixmapItem;
class QGraphicsSimpleTextItem;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onStartLinkClicked();
    void onStopLinkClicked();
    void onTakeoffClicked();
    void onLandClicked();
    void onExportCsvClicked();
    void onFleetSelectionChanged();
    void onMapProviderChanged(int index);
    void redrawTiles();

    void onLinkStateChanged(bool connected, const QString &address, quint16 port);
    void onLinkLost();
    void onLinkQualityChanged(double packetsPerSecond, int quality);
    void onPacketReceived(quint64 received, quint64 lost);
    void onPacketError(quint64 errors, const QString &reason);

    void onAltitudeSamples(quint8 sysid, double raw, double exponential, double kalman,
                           double complementary, double trueAltitude);
    void onFilterQualityChanged(quint8 sysid, double rmsRaw, double rmsExponential,
                                double rmsKalman, double rmsComplementary);
    void onTelemetryChanged(quint8 sysid, double lat, double lon, double altitude,
                            double verticalSpeed, const QString &mode);
    void onFilterChanged(int type, double alpha);
    void onFlightModeChanged(quint8 sysid, const QString &mode);

    void onVehicleAppeared(quint8 sysid);
    void onVehicleUpdated(quint8 sysid, double lat, double lon, double alt);
    void onVehicleLost(quint8 sysid);

    void onUavStatusChanged(quint8 sysid, bool healthy, const QString &status);
    void onCommandSent(int command, quint8 sysid, double parameter);
    void onCommandResult(int command, quint8 sysid, bool accepted, const QString &message);
    void onMavlinkError(const QString &message);

    void onPublishStatusChanged(const QString &status, bool mqtt);
    void onSubscriberMessage(const QString &source, const QString &topic, const QByteArray &payload);

private:
    struct EmulatorRow
    {
        UavSimulator *simulator = nullptr;
        QSpinBox *spinSysid = nullptr;
        QPushButton *button = nullptr;
    };

    void setupChart();
    void setupMap();
    void setupEmulators();
    void setupConnections();
    void selectChartVehicle(quint8 sysid);
    void updateSeriesEmphasis();
    void addLog(const QString &severity, quint8 sysid, const QString &text);
    void setPill(QLabel *label, const QString &text, const QString &color);
    void setCommandsEnabled(bool enabled);
    QColor vehicleColor(quint8 sysid) const;
    double chartTime() const;

    Ui::MainWindow *ui = nullptr;

    TelemetryModel *m_telemetryModel = nullptr;
    MavlinkManager *m_mavlinkManager = nullptr;
    FleetRegistry *m_fleetRegistry = nullptr;
    TelemetryHub *m_telemetryHub = nullptr;
    FlightLogger *m_flightLogger = nullptr;
    TelemetryPublisher *m_publisher = nullptr;
    TelemetrySubscriber *m_monitor = nullptr;
    QTimer *m_fleetTimer = nullptr;
    QVector<EmulatorRow> m_emulators;

    std::unique_ptr<OfflineTileProvider> m_offlineProvider;
    NetworkTileProvider *m_networkProvider = nullptr;
    QVector<MapProvider *> m_providers;
    MapProvider *m_mapProvider = nullptr;

    QGraphicsScene *m_scene = nullptr;
    QVector<QGraphicsPixmapItem *> m_tileItems;
    QVector<QPoint> m_tileNumbers;
    QMap<quint8, QGraphicsEllipseItem *> m_markers;
    QMap<quint8, QGraphicsSimpleTextItem *> m_markerLabels;

    QChart *m_chart = nullptr;
    QLineSeries *m_rawSeries = nullptr;
    QLineSeries *m_expSeries = nullptr;
    QLineSeries *m_kalmanSeries = nullptr;
    QLineSeries *m_compSeries = nullptr;
    QLineSeries *m_trueSeries = nullptr;
    QValueAxis *m_axisTime = nullptr;
    QValueAxis *m_axisAltitude = nullptr;

    QMap<quint8, int> m_rows;
    QMap<QString, int> m_subscriberCounts;
    QElapsedTimer m_clock;
    quint8 m_chartSysid = 0;
    quint64 m_lastLostCount = 0;
    bool m_linkLossDialogShown = false;

    static constexpr int kZoom = 15;
};

#endif
