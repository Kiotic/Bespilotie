#include "telemetryvalidator.h"
#include <QtGlobal>

bool TelemetryValidator::validate(double lat, double lon, double alt)
{
    if (qAbs(lat) > 90.0 || qAbs(lon) > 180.0) {
        error = QString("координаты вне физических пределов (%1, %2)").arg(lat).arg(lon);
        return false;
    }
    if (alt < 0.0 || alt > 5000.0) {
        error = QString("высота вне диапазона 0…5000 м (%1 м)").arg(alt, 0, 'f', 1);
        return false;
    }

    const QDateTime now = QDateTime::currentDateTime();
    if (hasLast) {
        const double dt = qMax(intervalSec, lastValidTime.msecsTo(now) / 1000.0);
        const double dAlt = qAbs(alt - lastAlt);
        if (dAlt > maxClimbRate * dt) {
            error = QString("невозможный скачок высоты: %1 м за %2 с")
                        .arg(dAlt, 0, 'f', 1)
                        .arg(dt, 0, 'f', 1);
            return false;
        }
    }

    lastAlt = alt;
    lastValidTime = now;
    hasLast = true;
    error.clear();
    return true;
}

bool TelemetryValidator::isConsistent(double baroAltitude, double gnssAltitude) const
{
    return qAbs(baroAltitude - gnssAltitude) <= MAX_SOURCE_DIFFERENCE;
}

bool TelemetryValidator::isFresh(const QDateTime &lastUpdate) const
{
    return lastUpdate.isValid() && lastUpdate.msecsTo(QDateTime::currentDateTime()) <= 2000;
}

QString TelemetryValidator::lastError() const
{
    return error;
}

void TelemetryValidator::reset()
{
    hasLast = false;
    error.clear();
}
