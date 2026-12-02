#ifndef TELEMETRYMODEL_H
#define TELEMETRYMODEL_H

#include <QObject>
#include <QMap>
#include <QString>
#include <QElapsedTimer>
#include <deque>
#include <array>

#include "altitudefilter.h"
#include "complementaryfilter.h"
#include "kalmanfilter1d.h"

class TelemetryModel : public QObject
{
    Q_OBJECT

public:
    enum FilterType { NoFilter = 0, Exponential = 1, Kalman = 2 };

    explicit TelemetryModel(QObject *parent = nullptr);

    void setFilterType(FilterType type);
    FilterType filterType() const;
    void setAlpha(double alpha);
    double alpha() const;

    void updateTelemetry(quint8 systemId, double latitude, double longitude, double altitude,
                         double verticalSpeed, double trueAltitude, const QString &flightMode);
    void updateLink(bool connected, const QString &address, quint16 port);

    bool isLinkConnected() const;
    bool hasVehicle(quint8 systemId) const;
    double altitude(quint8 systemId) const;
    QString flightMode(quint8 systemId) const;

signals:
    void telemetryChanged(quint8 systemId, double latitude, double longitude, double altitude,
                          double verticalSpeed, const QString &flightMode);
    void altitudeSamples(quint8 systemId, double raw, double exponential, double kalman,
                         double complementary, double trueAltitude);
    void filterQualityChanged(quint8 systemId, double rmsRaw, double rmsExponential,
                              double rmsKalman, double rmsComplementary);
    void flightModeChanged(quint8 systemId, const QString &mode);
    void filterChanged(int type, double alpha);
    void linkStateChanged(bool connected, const QString &address, quint16 port);

private:
    struct VehicleState
    {
        AltitudeFilter exponential{0.2};
        KalmanFilter1D kalman{0.1, 0.33};
        ComplementaryFilter complementary{0.95};
        QElapsedTimer clock;
        bool initialized = false;
        double altitude = 0.0;
        QString flightMode;
        std::deque<std::array<double, 4>> squaredErrors;
        std::array<double, 4> errorSums{{0.0, 0.0, 0.0, 0.0}};
    };

    static constexpr int kRmsWindow = 100;

    QMap<quint8, VehicleState> m_vehicles;
    FilterType m_filterType = Exponential;
    double m_alpha = 0.2;
    bool m_linkConnected = false;
    QString m_lastAddress;
    quint16 m_lastPort = 0;
};

#endif
