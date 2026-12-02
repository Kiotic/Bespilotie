#ifndef TELEMETRYMODEL_H
#define TELEMETRYMODEL_H

#include <QObject>
#include <QMap>
#include <QDateTime>
#include <QElapsedTimer>
#include "telemetryvalidator.h"

class TelemetryModel : public QObject
{
    Q_OBJECT

public:
    explicit TelemetryModel(QObject *parent = nullptr);

    bool isNavigationValid() const;
    double altitude() const;
    quint64 rejectedPackets() const;
    quint64 ignoredPackets() const;
    bool isQuarantined(quint8 sysid) const;
    int quarantineSecondsLeft(quint8 sysid) const;

    static constexpr int BAD_PACKETS_FOR_QUARANTINE = 3;
    static constexpr int QUARANTINE_MS = 10000;

public slots:
    void onTelemetry(quint8 sysid, double lat, double lon, double baroAltitude,
                     double gnssAltitude, double verticalSpeed);
    void onHeartbeat(quint8 sysid, quint8 status);

signals:
    void telemetryChanged(quint8 sysid, double lat, double lon, double altitude,
                          double gnssAltitude, double verticalSpeed);
    void telemetryRejected(quint8 sysid, const QString &reason, quint64 rejectedTotal);
    void consistencyChanged(quint8 sysid, bool consistent, double difference);
    void quarantineChanged(quint8 sysid, bool active, const QString &reason);
    void fault_detected(quint8 sysid, const QString &reason);
    void uavStatusChanged(quint8 sysid, bool healthy);

private:
    struct SourceState
    {
        TelemetryValidator validator;
        int badInRow = 0;
        bool quarantined = false;
        QElapsedTimer quarantineTimer;
        bool consistent = true;
        int status = -1;
    };

    bool updateQuarantine(quint8 sysid, SourceState &source);

    QMap<quint8, SourceState> m_sources;
    double m_latitude = 0.0;
    double m_longitude = 0.0;
    double m_altitude = 0.0;
    double m_gnssAltitude = 0.0;
    quint8 m_lastSysid = 0;
    QDateTime m_lastUpdate;
    quint64 m_rejected = 0;
    quint64 m_ignored = 0;
};

#endif
