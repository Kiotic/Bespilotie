#ifndef LINKMONITOR_H
#define LINKMONITOR_H

#include <QObject>
#include <QElapsedTimer>
#include <QString>

enum class LinkState { Normal, Degraded, Lost, Recovering };

class LinkMonitor : public QObject
{
    Q_OBJECT

public:
    explicit LinkMonitor(QObject *parent = nullptr);

    LinkState state() const;
    static QString stateName(LinkState state);

signals:
    void linkStateChanged(LinkState state);

public slots:
    void onPacketReceived();
    void check();

private:
    void setState(LinkState next);

    static constexpr int kDegradedMs = 1000;
    static constexpr int kLostMs = 3000;
    static constexpr int kRecoveryPackets = 10;

    QElapsedTimer silence;
    LinkState state_ = LinkState::Lost;
    int recoveryPackets = 0;
};

#endif
