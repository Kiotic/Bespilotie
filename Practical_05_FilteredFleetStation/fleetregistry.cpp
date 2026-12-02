#include "fleetregistry.h"

FleetRegistry::FleetRegistry(QObject *parent)
    : QObject(parent)
{
}

int FleetRegistry::vehicleCount() const
{
    return m_fleet.size();
}

bool FleetRegistry::contains(quint8 sysid) const
{
    return m_fleet.contains(sysid);
}

void FleetRegistry::onTelemetry(quint8 sysid, double lat, double lon, double alt)
{
    if (!m_fleet.contains(sysid)) {
        emit vehicleAppeared(sysid);
    }

    VehicleState &vehicle = m_fleet[sysid];
    vehicle.lastSeen.restart();
    vehicle.lat = lat;
    vehicle.lon = lon;
    vehicle.alt = alt;

    emit vehicleUpdated(sysid, lat, lon, alt);
}

void FleetRegistry::checkTimeouts()
{
    for (auto it = m_fleet.begin(); it != m_fleet.end(); ) {
        if (it->lastSeen.elapsed() > kTimeoutMs) {
            const quint8 sysid = it.key();
            it = m_fleet.erase(it);
            emit vehicleLost(sysid);
        } else {
            ++it;
        }
    }
}
