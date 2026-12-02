#include "flightstatemachine.h"
#include "protocolheader.h"

FlightStateMachine::FlightStateMachine(QObject *parent)
    : QObject(parent)
{
}

FlightMode FlightStateMachine::mode() const
{
    return current;
}

void FlightStateMachine::setTakeoffTarget(double altitude)
{
    takeoffTarget = altitude;
}

bool FlightStateMachine::requestTransition(FlightMode next, bool linkOk, bool navOk)
{
    if (!allowed(current, next)) {
        reject(next, QString("Переход %1 → %2 запрещён").arg(modeName(current), modeName(next)));
        return false;
    }
    if (next == FlightMode::Takeoff && !linkOk) {
        reject(next, "Взлёт запрещён: нет устойчивой связи (linkOk = false)");
        return false;
    }
    if (next == FlightMode::Takeoff && !navOk) {
        reject(next, "Взлёт запрещён: навигация недостоверна (navOk = false)");
        return false;
    }

    current = next;
    emit modeChanged(current);
    return true;
}

void FlightStateMachine::onAltitude(double altitude)
{
    if (current == FlightMode::Takeoff && altitude >= takeoffTarget - 1.0) {
        requestTransition(FlightMode::Cruise);
    } else if (current == FlightMode::Return && altitude < 10.0) {
        requestTransition(FlightMode::Land);
    } else if (current == FlightMode::Land && altitude < 0.3) {
        requestTransition(FlightMode::Idle);
    }
}

void FlightStateMachine::onCommandFailed(int command)
{
    if (command == MyProtocol::CMD_TAKEOFF && current == FlightMode::Takeoff) {
        requestTransition(FlightMode::Armed);
    }
}

void FlightStateMachine::reject(FlightMode next, const QString &reason)
{
    emit transitionRejected(current, next, reason);
}

bool FlightStateMachine::allowed(FlightMode from, FlightMode to)
{
    switch (from) {
    case FlightMode::Idle:
        return to == FlightMode::Armed || to == FlightMode::Fault;
    case FlightMode::Armed:
        return to == FlightMode::Takeoff || to == FlightMode::Fault;
    case FlightMode::Takeoff:
        return to == FlightMode::Cruise || to == FlightMode::Fault || to == FlightMode::Armed;
    case FlightMode::Cruise:
        return to == FlightMode::Return || to == FlightMode::Land || to == FlightMode::Fault;
    case FlightMode::Return:
        return to == FlightMode::Land;
    case FlightMode::Land:
        return to == FlightMode::Idle;
    case FlightMode::Fault:
        return to == FlightMode::Land;
    }
    return false;
}

QVector<QPair<FlightMode, FlightMode>> FlightStateMachine::allowedTransitions()
{
    QVector<QPair<FlightMode, FlightMode>> result;
    for (int from = 0; from <= int(FlightMode::Fault); ++from) {
        for (int to = 0; to <= int(FlightMode::Fault); ++to) {
            if (allowed(FlightMode(from), FlightMode(to))) {
                result.append(qMakePair(FlightMode(from), FlightMode(to)));
            }
        }
    }
    return result;
}

QString FlightStateMachine::modeName(FlightMode mode)
{
    switch (mode) {
    case FlightMode::Idle: return "Idle";
    case FlightMode::Armed: return "Armed";
    case FlightMode::Takeoff: return "Takeoff";
    case FlightMode::Cruise: return "Cruise";
    case FlightMode::Return: return "Return";
    case FlightMode::Land: return "Land";
    case FlightMode::Fault: return "Fault";
    }
    return "?";
}
