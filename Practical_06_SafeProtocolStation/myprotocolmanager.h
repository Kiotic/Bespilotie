#ifndef MYPROTOCOLMANAGER_H
#define MYPROTOCOLMANAGER_H

#include <QObject>
#include <QUdpSocket>
#include <QHostAddress>
#include <QHash>
#include <QMap>

class MyProtocolManager : public QObject
{
    Q_OBJECT

public:
    explicit MyProtocolManager(QObject *parent = nullptr);

    bool start(quint16 listenPort);
    void stop();
    bool isListening() const;

    void setAcceptNewerVersions(bool accept);
    void setCommandParameter(int command, double value);

    quint64 receivedPackets() const;
    quint64 lostPackets() const;
    quint64 errorPackets() const;
    QString lastSender() const;

public slots:
    void transmitCommand(int command);

signals:
    void telemetryReceived(quint8 sysid, double lat, double lon, double baroAltitude,
                           double gnssAltitude, double verticalSpeed);
    void heartbeatReceived(quint8 sysid, quint8 status);
    void ackReceived(int command, bool accepted);
    void commandRejected(int command);
    void packetReceived(quint64 received, quint64 lost);
    void packetError(quint64 errors, const QString &reason);
    void newerVersionPacket(int version, int extraBytes, quint64 count);
    void frameChecked(quint16 seq, quint16 checksum, quint8 msgid);
    void commandTransmitted(int command, double parameter, quint16 seq);
    void errorOccurred(const QString &message);

private slots:
    void onReadyRead();

private:
    bool processDatagram(const QByteArray &data);

    static constexpr quint8 kSystemId = 255;

    QUdpSocket *m_udpSocket = nullptr;
    QHostAddress m_uavAddress;
    quint16 m_uavPort = 0;
    QString m_lastSender;

    QHash<quint8, int> m_lastSequence;
    QMap<int, double> m_commandParameters;
    quint16 m_sequence = 0;
    bool m_acceptNewer = true;

    quint64 m_receivedPackets = 0;
    quint64 m_lostPackets = 0;
    quint64 m_errorPackets = 0;
    quint64 m_newerPackets = 0;
};

#endif
