#ifndef COMMANDTRACKER_H
#define COMMANDTRACKER_H

#include <QObject>
#include <QMap>
#include <QElapsedTimer>
#include <QString>

class CommandTracker : public QObject
{
    Q_OBJECT

public:
    explicit CommandTracker(QObject *parent = nullptr);

    bool isPending(int cmd) const;
    int attempt(int cmd) const;

    static constexpr int MAX_ATTEMPTS = 3;
    static constexpr int ACK_TIMEOUT_MS = 1000;

signals:
    void commandSent(int cmd);
    void resendCommand(int cmd);
    void commandConfirmed(int cmd);
    void commandTimedOut(int cmd, const QString &reason);

public slots:
    void sendCommand(int cmd);
    void onAckReceived(int cmd);
    void checkPending();

private:
    QMap<int, QElapsedTimer> pendingCommands;
    QMap<int, int> retries;
};

#endif
