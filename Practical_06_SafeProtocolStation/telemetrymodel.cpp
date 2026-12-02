#include "telemetrymodel.h"
#include "protocolheader.h"
#include <QtGlobal>

TelemetryModel::TelemetryModel(QObject *parent)
    : QObject(parent)
{
}

void TelemetryModel::onTelemetry(quint8 sysid, double lat, double lon, double baroAltitude,
                                 double gnssAltitude, double verticalSpeed)
{
    SourceState &source = m_sources[sysid];

    if (updateQuarantine(sysid, source)) {
        m_ignored++;
        return;
    }

    if (!source.validator.validate(lat, lon, baroAltitude)) {
        m_rejected++;
        source.badInRow++;
        emit telemetryRejected(sysid, source.validator.lastError(), m_rejected);

        if (source.badInRow >= BAD_PACKETS_FOR_QUARANTINE) {
            source.quarantined = true;
            source.quarantineTimer.start();
            emit quarantineChanged(sysid, true,
                                   QString("%1 некорректных пакетов подряд, данные игнорируются %2 с")
                                       .arg(source.badInRow)
                                       .arg(QUARANTINE_MS / 1000));
        }
        return;
    }
    source.badInRow = 0;

    const bool consistent = source.validator.isConsistent(baroAltitude, gnssAltitude);
    if (consistent != source.consistent) {
        source.consistent = consistent;
        emit consistencyChanged(sysid, consistent, baroAltitude - gnssAltitude);
    }

    m_lastSysid = sysid;
    m_latitude = lat;
    m_longitude = lon;
    m_altitude = baroAltitude;
    m_gnssAltitude = gnssAltitude;
    m_lastUpdate = QDateTime::currentDateTime();

    emit telemetryChanged(sysid, lat, lon, baroAltitude, gnssAltitude, verticalSpeed);
}

void TelemetryModel::onHeartbeat(quint8 sysid, quint8 status)
{
    SourceState &source = m_sources[sysid];
    if (source.status == status) {
        return;
    }
    source.status = status;

    if (status == MyProtocol::STATUS_SENSOR_FAILURE) {
        emit uavStatusChanged(sysid, false);
        emit fault_detected(sysid, "отказ сенсора на борту");
    } else {
        emit uavStatusChanged(sysid, true);
    }
}

bool TelemetryModel::updateQuarantine(quint8 sysid, SourceState &source)
{
    if (!source.quarantined) {
        return false;
    }
    if (source.quarantineTimer.elapsed() < QUARANTINE_MS) {
        return true;
    }
    source.quarantined = false;
    source.badInRow = 0;
    source.validator.reset();
    emit quarantineChanged(sysid, false, "карантин истёк, данные снова принимаются");
    return false;
}

bool TelemetryModel::isNavigationValid() const
{
    if (m_lastSysid == 0 || !m_sources.contains(m_lastSysid)) {
        return false;
    }
    const SourceState &source = m_sources[m_lastSysid];
    return !source.quarantined && source.consistent && source.validator.isFresh(m_lastUpdate);
}

double TelemetryModel::altitude() const { return m_altitude; }
quint64 TelemetryModel::rejectedPackets() const { return m_rejected; }
quint64 TelemetryModel::ignoredPackets() const { return m_ignored; }

bool TelemetryModel::isQuarantined(quint8 sysid) const
{
    return m_sources.contains(sysid) && m_sources[sysid].quarantined;
}

int TelemetryModel::quarantineSecondsLeft(quint8 sysid) const
{
    if (!isQuarantined(sysid)) {
        return 0;
    }
    const qint64 left = QUARANTINE_MS - m_sources[sysid].quarantineTimer.elapsed();
    return static_cast<int>(qMax<qint64>(0, (left + 999) / 1000));
}
