#include "telemetrymodel.h"
#include <QtMath>

TelemetryModel::TelemetryModel(QObject *parent)
    : QObject(parent)
{
}

void TelemetryModel::setFilterType(FilterType type)
{
    if (type == m_filterType) {
        return;
    }
    m_filterType = type;
    emit filterChanged(m_filterType, m_alpha);
}

TelemetryModel::FilterType TelemetryModel::filterType() const
{
    return m_filterType;
}

void TelemetryModel::setAlpha(double alpha)
{
    m_alpha = qBound(0.05, alpha, 1.0);
    for (VehicleState &vehicle : m_vehicles) {
        vehicle.exponential.setAlpha(m_alpha);
    }
    emit filterChanged(m_filterType, m_alpha);
}

double TelemetryModel::alpha() const
{
    return m_alpha;
}

void TelemetryModel::updateTelemetry(quint8 systemId, double latitude, double longitude, double altitude,
                                     double verticalSpeed, double trueAltitude, const QString &flightMode)
{
    VehicleState &vehicle = m_vehicles[systemId];

    double dt = 0.1;
    if (!vehicle.initialized) {
        vehicle.exponential.setAlpha(m_alpha);
        vehicle.exponential.reset(altitude);
        vehicle.kalman.reset(altitude);
        vehicle.complementary.reset(altitude);
        vehicle.clock.start();
        vehicle.initialized = true;
    } else {
        dt = qBound(0.02, vehicle.clock.restart() / 1000.0, 1.0);
    }

    const double exponential = vehicle.exponential.update(altitude);
    const double kalman = vehicle.kalman.update(altitude, dt);
    const double complementary = vehicle.complementary.update(verticalSpeed, altitude, dt);

    const std::array<double, 4> errors{{
        qPow(altitude - trueAltitude, 2),
        qPow(exponential - trueAltitude, 2),
        qPow(kalman - trueAltitude, 2),
        qPow(complementary - trueAltitude, 2)}};
    vehicle.squaredErrors.push_back(errors);
    for (int i = 0; i < 4; ++i) {
        vehicle.errorSums[i] += errors[i];
    }
    if (static_cast<int>(vehicle.squaredErrors.size()) > kRmsWindow) {
        for (int i = 0; i < 4; ++i) {
            vehicle.errorSums[i] -= vehicle.squaredErrors.front()[i];
        }
        vehicle.squaredErrors.pop_front();
    }
    const double count = static_cast<double>(vehicle.squaredErrors.size());

    switch (m_filterType) {
    case NoFilter:
        vehicle.altitude = altitude;
        break;
    case Exponential:
        vehicle.altitude = exponential;
        break;
    case Kalman:
        vehicle.altitude = kalman;
        break;
    }

    if (flightMode != vehicle.flightMode) {
        vehicle.flightMode = flightMode;
        emit flightModeChanged(systemId, flightMode);
    }

    emit altitudeSamples(systemId, altitude, exponential, kalman, complementary, trueAltitude);
    emit filterQualityChanged(systemId,
                              qSqrt(qMax(0.0, vehicle.errorSums[0]) / count),
                              qSqrt(qMax(0.0, vehicle.errorSums[1]) / count),
                              qSqrt(qMax(0.0, vehicle.errorSums[2]) / count),
                              qSqrt(qMax(0.0, vehicle.errorSums[3]) / count));
    emit telemetryChanged(systemId, latitude, longitude, vehicle.altitude, verticalSpeed, flightMode);
}

void TelemetryModel::updateLink(bool connected, const QString &address, quint16 port)
{
    if (connected == m_linkConnected) {
        return;
    }
    m_linkConnected = connected;
    m_lastAddress = address;
    m_lastPort = port;
    emit linkStateChanged(m_linkConnected, m_lastAddress, m_lastPort);
}

bool TelemetryModel::isLinkConnected() const
{
    return m_linkConnected;
}

bool TelemetryModel::hasVehicle(quint8 systemId) const
{
    return m_vehicles.contains(systemId);
}

double TelemetryModel::altitude(quint8 systemId) const
{
    return m_vehicles.value(systemId).altitude;
}

QString TelemetryModel::flightMode(quint8 systemId) const
{
    return m_vehicles.value(systemId).flightMode;
}
