#ifndef TELEMETRYPUBLISHER_H
#define TELEMETRYPUBLISHER_H

#include <QObject>
#include <QByteArray>
#include <QString>

class QUdpSocket;
#ifdef HAVE_QT_MQTT
class QMqttClient;
#endif

class TelemetryPublisher : public QObject
{
    Q_OBJECT

public:
    explicit TelemetryPublisher(QObject *parent = nullptr);

    void start();
    bool isMqttConnected() const;
    quint64 publishedMessages() const;

    static constexpr quint16 MONITOR_PORT = 14600;
    static constexpr quint16 EXTERNAL_CLIENT_PORT = 14601;

public slots:
    void publish(quint8 sysid, double lat, double lon, double alt);

signals:
    void statusChanged(const QString &status, bool mqtt);
    void messageEcho(const QString &topic, const QByteArray &payload);

private:
    QUdpSocket *m_udpSocket = nullptr;
#ifdef HAVE_QT_MQTT
    QMqttClient *m_client = nullptr;
#endif
    bool m_mqttConnected = false;
    quint64 m_published = 0;
};

#endif
