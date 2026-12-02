#ifndef FLEETREGISTRY_H
#define FLEETREGISTRY_H

#include <QObject>
#include <QMap>
#include <QElapsedTimer>

class FleetRegistry : public QObject
{
    Q_OBJECT

public:
    explicit FleetRegistry(QObject *parent = nullptr);

    int vehicleCount() const;
    bool contains(quint8 sysid) const;

signals:
    void vehicleAppeared(quint8 sysid);
    void vehicleUpdated(quint8 sysid, double lat, double lon, double alt);
    void vehicleLost(quint8 sysid);

public slots:
    void onTelemetry(quint8 sysid, double lat, double lon, double alt);
    void checkTimeouts();

private:
    struct VehicleState
    {
        QElapsedTimer lastSeen;
        double lat = 0.0;
        double lon = 0.0;
        double alt = 0.0;
    };

    static constexpr int kTimeoutMs = 3000;
    QMap<quint8, VehicleState> m_fleet;
};

#endif
