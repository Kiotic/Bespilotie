#ifndef MAVLINKMANAGER_H
#define MAVLINKMANAGER_H

#include <QObject>
#include <QUdpSocket>
#include <QHostAddress>
#include <QDateTime>
#include <QTimer>
#include <QHash>
#include <QPair>

#include "mavlinkmessageparser.h"

class TelemetryModel;

class MavlinkManager : public QObject
{
    Q_OBJECT

public:
    enum LinkQuality { QualityBad = 0, QualityWeak = 1, QualityGood = 2 };

    explicit MavlinkManager(TelemetryModel *telemetry, QObject *parent = nullptr);

    bool start(quint16 listenPort);
    void stop();
    bool isListening() const;

    quint64 receivedPackets() const;
    quint64 lostPackets() const;
    quint64 errorPackets() const;
    QString lastSender() const;
    QDateTime lastPacketTime() const;
    bool isWaitingAck() const;

public slots:
    void sendTakeoff(quint8 systemId, double targetAltitude);
    void sendLand(quint8 systemId);

signals:
    void telemetryReceived(quint8 systemId, double latitude, double longitude, double altitude,
                           double verticalSpeed, double trueAltitude, const QString &flightMode);
    void linkStateChanged(bool connected, const QString &address, quint16 port);
    void linkLost();
    void linkQualityChanged(double packetsPerSecond, int quality);
    void packetReceived(quint64 received, quint64 lost);
    void packetError(quint64 errors, const QString &reason);
    void uavStatusChanged(quint8 systemId, bool healthy, const QString &status);
    void commandSent(int command, quint8 systemId, double parameter);
    void commandResult(int command, quint8 systemId, bool accepted, const QString &message);
    void errorOccurred(const QString &message);

private slots:
    void onReadyRead();
    void checkLinkTimeout();
    void onAckTimeout();

private:
    bool processDatagram(const QByteArray &data, const QHostAddress &sender, quint16 senderPort);
    void handleHeartbeat(const MavlinkFrame &frame);
    void handleGlobalPosition(const MavlinkFrame &frame);
    void handleCommandAck(const MavlinkFrame &frame);
    void sendCommand(quint8 systemId, const CommandLongMessage &command, double parameter);

    static constexpr quint8 kSystemId = 255;
    static constexpr quint8 kComponentId = 190;
    static constexpr int kLinkTimeoutMs = 3000;
    static constexpr int kAckTimeoutMs = 3000;

    QUdpSocket *m_udpSocket = nullptr;
    TelemetryModel *m_telemetry = nullptr;
    QTimer *m_linkTimer = nullptr;
    QTimer *m_ackTimer = nullptr;

    QHash<quint8, QPair<QHostAddress, quint16>> m_vehicleEndpoints;
    QHash<quint8, qint64> m_lastSequence;
    QHash<quint8, QString> m_flightModes;
    QHash<quint8, int> m_systemStatus;
    quint8 m_sequence = 0;

    quint64 m_receivedPackets = 0;
    quint64 m_lostPackets = 0;
    quint64 m_errorPackets = 0;
    quint64 m_packetsSinceCheck = 0;

    bool m_linkConnected = false;
    QString m_lastSender;
    QDateTime m_lastPacketTime;

    int m_pendingCommand = -1;
    quint8 m_pendingSystemId = 0;
};

#endif
