#include "commandtracker.h"

CommandTracker::CommandTracker(QObject *parent)
    : QObject(parent)
{
}

bool CommandTracker::isPending(int cmd) const
{
    return pendingCommands.contains(cmd);
}

int CommandTracker::attempt(int cmd) const
{
    return retries.value(cmd, 0) + 1;
}

void CommandTracker::sendCommand(int cmd)
{
    pendingCommands[cmd].start();
    retries[cmd] = 0;
    emit commandSent(cmd);
}

void CommandTracker::onAckReceived(int cmd)
{
    if (!pendingCommands.contains(cmd)) {
        return;
    }
    pendingCommands.remove(cmd);
    retries.remove(cmd);
    emit commandConfirmed(cmd);
}

void CommandTracker::checkPending()
{
    for (auto it = pendingCommands.begin(); it != pendingCommands.end(); ) {
        if (it->elapsed() > ACK_TIMEOUT_MS) {
            const int cmd = it.key();
            if (++retries[cmd] < MAX_ATTEMPTS) {
                it->restart();
                emit resendCommand(cmd);
                ++it;
            } else {
                retries.remove(cmd);
                it = pendingCommands.erase(it);
                emit commandTimedOut(cmd, "Подтверждение не получено");
            }
        } else {
            ++it;
        }
    }
}
