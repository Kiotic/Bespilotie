#ifndef FLIGHTSTATEMACHINE_H
#define FLIGHTSTATEMACHINE_H

#include <QObject>
#include <QString>
#include <QVector>
#include <QPair>

enum class FlightMode {
    Idle, Armed, Takeoff, Cruise, Return, Land, Fault
};

class FlightStateMachine : public QObject
{
    Q_OBJECT

public:
    explicit FlightStateMachine(QObject *parent = nullptr);

    FlightMode mode() const;
    void setTakeoffTarget(double altitude);

    static QString modeName(FlightMode mode);
    static QVector<QPair<FlightMode, FlightMode>> allowedTransitions();

signals:
    void modeChanged(FlightMode mode);
    void transitionRejected(FlightMode from, FlightMode to, const QString &reason);

public slots:
    bool requestTransition(FlightMode next, bool linkOk = true, bool navOk = true);
    void onAltitude(double altitude);
    void onCommandFailed(int command);

private:
    static bool allowed(FlightMode from, FlightMode to);
    void reject(FlightMode next, const QString &reason);

    FlightMode current = FlightMode::Idle;
    double takeoffTarget = 50.0;
};

#endif
