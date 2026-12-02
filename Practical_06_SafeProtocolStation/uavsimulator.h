#ifndef UAVSIMULATOR_H
#define UAVSIMULATOR_H

#include <QObject>
#include <QUdpSocket>
#include <QTimer>

class UavSimulator : public QObject
{
    Q_OBJECT

public:
    explicit UavSimulator(QObject *parent = nullptr);

    void start(const QString &targetAddress, quint16 targetPort);
    void stop();
    bool isRunning() const;
    quint16 localPort() const;

    void setProtocolVersion(int version);
    void setAckProbability(int percent);
    void setSensorFailure(bool failed);
    void setGnssFault(bool failed);
    void corruptCoordinates(int packets);
    void altitudeJump();
    void corruptNextPacket();
    void skipPackets(int count);

signals:
    void runningChanged(bool running);
    void packetSent(quint16 seq, quint16 checksum, quint8 msgid);
    void commandReceived(int command, double parameter, bool delivered, bool accepted);

private slots:
    void sendTelemetry();
    void onReadyRead();

private:
    enum class Phase { Ground, Climb, Hold, ReturnHome, Descend };

    void updateFlight(double dt);
    void sendPacket(quint8 msgid, const QByteArray &payload);
    void handleCommand(int command, double parameter);

    QUdpSocket *m_udpSocket = nullptr;
    QTimer *m_timer = nullptr;
    QString m_targetAddress;
    quint16 m_targetPort = 0;

    Phase m_phase = Phase::Ground;
    double m_homeLatitude = 55.752220;
    double m_homeLongitude = 37.615560;
    double m_latitude = 55.752220;
    double m_longitude = 37.615560;
    double m_altitude = 0.0;
    double m_verticalSpeed = 0.0;
    double m_targetAltitude = 0.0;
    double m_orbitAngle = 0.0;
    double m_battery = 100.0;

    quint16 m_sequence = 0;
    int m_tick = 0;
    int m_protocolVersion = 1;
    int m_ackProbability = 50;
    int m_corruptCoordinates = 0;
    int m_packetsToSkip = 0;
    bool m_altitudeJump = false;
    bool m_corruptNextPacket = false;
    bool m_sensorFailure = false;
    bool m_gnssFault = false;
    bool m_running = false;
};

#endif
