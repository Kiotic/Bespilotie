#include "telemetryhub.h"

TelemetryHub::TelemetryHub(QObject *parent)
    : QObject(parent)
{
}

quint64 TelemetryHub::publishedCount() const
{
    return m_publishedCount;
}

void TelemetryHub::publish(quint8 sysid, double lat, double lon, double alt)
{
    m_publishedCount++;
    emit broadcast(sysid, lat, lon, alt);
}
