#include "linkmonitor.h"

LinkMonitor::LinkMonitor(QObject *parent)
    : QObject(parent)
{
}

LinkState LinkMonitor::state() const
{
    return state_;
}

void LinkMonitor::onPacketReceived()
{
    silence.start();

    if (state_ == LinkState::Lost || state_ == LinkState::Degraded) {
        recoveryPackets = 0;
        setState(LinkState::Recovering);
    } else if (state_ == LinkState::Recovering) {
        if (++recoveryPackets >= kRecoveryPackets) {
            setState(LinkState::Normal);
        }
    }
}

void LinkMonitor::check()
{
    if (!silence.isValid()) {
        return;
    }

    const qint64 ms = silence.elapsed();
    LinkState next = state_;
    if (ms > kDegradedMs && ms <= kLostMs) {
        next = LinkState::Degraded;
    } else if (ms > kLostMs) {
        next = LinkState::Lost;
    }
    setState(next);
}

void LinkMonitor::setState(LinkState next)
{
    if (next != state_) {
        state_ = next;
        emit linkStateChanged(state_);
    }
}

QString LinkMonitor::stateName(LinkState state)
{
    switch (state) {
    case LinkState::Normal: return "Normal";
    case LinkState::Degraded: return "Degraded";
    case LinkState::Lost: return "Lost";
    case LinkState::Recovering: return "Recovering";
    }
    return "?";
}
