#ifndef TELEMETRYSUBSCRIBER_H
#define TELEMETRYSUBSCRIBER_H

#include <QObject>
#include <QByteArray>
#include <QString>

class QUdpSocket;
#ifdef HAVE_QT_MQTT
class QMqttClient;
#endif

class TelemetrySubscriber : public QObject
{
    Q_OBJECT

public:
    explicit TelemetrySubscriber(quint16 udpPort, bool useMqtt, QObject *parent = nullptr);
    bool isListening() const;

signals:
    void messageReceived(const QString &source, const QString &topic, const QByteArray &payload);
    void statusChanged(const QString &status);

private slots:
    void onReadyRead();

private:
    QUdpSocket *m_udpSocket = nullptr;
#ifdef HAVE_QT_MQTT
    QMqttClient *m_client = nullptr;
#endif
    bool m_listening = false;
};

#endif
