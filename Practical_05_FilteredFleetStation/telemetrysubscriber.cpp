#include "telemetrysubscriber.h"

#include <QUdpSocket>
#include <QHostAddress>
#include <QNetworkDatagram>

#ifdef HAVE_QT_MQTT
#include <QtMqtt/QMqttClient>
#include <QtMqtt/QMqttTopicName>
#include <QtMqtt/QMqttTopicFilter>
#endif

TelemetrySubscriber::TelemetrySubscriber(quint16 udpPort, bool useMqtt, QObject *parent)
    : QObject(parent)
{
    m_udpSocket = new QUdpSocket(this);
    m_listening = m_udpSocket->bind(QHostAddress::LocalHost, udpPort);
    connect(m_udpSocket, &QUdpSocket::readyRead, this, &TelemetrySubscriber::onReadyRead);

#ifdef HAVE_QT_MQTT
    if (useMqtt) {
        m_client = new QMqttClient(this);
        m_client->setHostname("localhost");
        m_client->setPort(1883);
        connect(m_client, &QMqttClient::connected, this, [this]() {
            m_client->subscribe(QMqttTopicFilter(QStringLiteral("uav/#")));
            emit statusChanged("MQTT: подписка на uav/#");
        });
        connect(m_client, &QMqttClient::messageReceived, this,
                [this](const QByteArray &message, const QMqttTopicName &topic) {
                    emit messageReceived("MQTT", topic.name(), message);
                });
        m_client->connectToHost();
    }
#else
    Q_UNUSED(useMqtt);
#endif
}

bool TelemetrySubscriber::isListening() const
{
    return m_listening;
}

void TelemetrySubscriber::onReadyRead()
{
    while (m_udpSocket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_udpSocket->receiveDatagram();
        const QByteArray data = datagram.data();
        const int space = data.indexOf(' ');
        if (space <= 0) {
            continue;
        }
        emit messageReceived("UDP", QString::fromUtf8(data.left(space)), data.mid(space + 1));
    }
}
