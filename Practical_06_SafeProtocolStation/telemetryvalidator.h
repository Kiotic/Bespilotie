#ifndef TELEMETRYVALIDATOR_H
#define TELEMETRYVALIDATOR_H

#include <QDateTime>
#include <QString>

class TelemetryValidator
{
public:
    bool validate(double lat, double lon, double alt);
    bool isConsistent(double baroAltitude, double gnssAltitude) const;
    bool isFresh(const QDateTime &lastUpdate) const;
    QString lastError() const;
    void reset();

    static constexpr double MAX_SOURCE_DIFFERENCE = 50.0;

private:
    double lastAlt = 0.0;
    double maxClimbRate = 15.0;
    double intervalSec = 0.1;
    bool hasLast = false;
    QDateTime lastValidTime;
    QString error;
};

#endif
