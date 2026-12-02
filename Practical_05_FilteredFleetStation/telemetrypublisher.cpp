#include "telemetrypublisher.h"

#include <QUdpSocket>
#include <QHostAddress>
#include <QJsonObject>
#include <QJsonDocument>
#include <QDateTime>

#ifdef HAVE_QT_MQTT
#include <QtMqtt/QMqttClient>
#include <QtMqtt/QMqttTopicName>
#include <QtMqtt/QMqttTopicFilter>
#endif

TelemetryPublisher::TelemetryPublisher(QObject *parent)
    : QObject(parent)
{
    m_udpSocket = new QUdpSocket(this);
}

void TelemetryPublisher::start()
{
#ifdef HAVE_QT_MQTT
    m_client = new QMqttClient(this);
    m_client->setHostname("localhost");
    m_client->setPort(1883);

    connect(m_client, &QMqttClient::connected, this, [this]() {
        m_mqttConnected = true;
        m_client->subscribe(QMqttTopicFilter(QStringLiteral("uav/#")));
        emit statusChanged("MQTT: подключено к localhost:1883, топики uav/<sysid>/telemetry", true);
    });
    connect(m_client, &QMqttClient::disconnected, this, [this]() {
        m_mqttConnected = false;
        emit statusChanged("Брокер MQTT недоступен → учебный UDP 127.0.0.1:14600/14601", false);
    });
    connect(m_client, &QMqttClient::messageReceived, this,
            [this](const QByteArray &message, const QMqttTopicName &topic) {
                emit messageEcho(topic.name(), message);
            });

    emit statusChanged("MQTT: подключение к localhost:1883…", false);
    m_client->connectToHost();
#else
    emit statusChanged("Модуль Qt MQTT не найден → учебный UDP 127.0.0.1:14600/14601", false);
#endif
}

bool TelemetryPublisher::isMqttConnected() const
{
    return m_mqttConnected;
}

quint64 TelemetryPublisher::publishedMessages() const
{
    return m_published;
}

void TelemetryPublisher::publish(quint8 sysid, double lat, double lon, double alt)
{
    const QString topic = QString("uav/%1/telemetry").arg(int(sysid));
    const QJsonObject obj {
        {"sysid", int(sysid)},
        {"lat", lat},
        {"lon", lon},
        {"alt", alt},
        {"time", QDateTime::currentDateTime().toString(Qt::ISODateWithMs)}
    };
    const QByteArray payload = QJsonDocument(obj).toJson(QJsonDocument::Compact);

#ifdef HAVE_QT_MQTT
    if (m_mqttConnected) {
        m_client->publish(QMqttTopicName(topic), payload);
        m_published++;
        return;
    }
#endif

    const QByteArray datagram = topic.toUtf8() + ' ' + payload;
    m_udpSocket->writeDatagram(datagram, QHostAddress::LocalHost, MONITOR_PORT);
    m_udpSocket->writeDatagram(datagram, QHostAddress::LocalHost, EXTERNAL_CLIENT_PORT);
    m_published++;
}
