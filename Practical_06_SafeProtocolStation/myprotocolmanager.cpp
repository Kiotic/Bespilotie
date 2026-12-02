#include "myprotocolmanager.h"
#include "myprotocolparser.h"

#include <QNetworkDatagram>

MyProtocolManager::MyProtocolManager(QObject *parent)
    : QObject(parent)
{
}

bool MyProtocolManager::start(quint16 listenPort)
{
    stop();

    m_udpSocket = new QUdpSocket(this);
    if (!m_udpSocket->bind(QHostAddress::AnyIPv4, listenPort)) {
        emit errorOccurred(QString("Не удалось открыть UDP-порт %1: %2")
                               .arg(listenPort)
                               .arg(m_udpSocket->errorString()));
        m_udpSocket->deleteLater();
        m_udpSocket = nullptr;
        return false;
    }
    connect(m_udpSocket, &QUdpSocket::readyRead, this, &MyProtocolManager::onReadyRead);
    m_lastSequence.clear();
    return true;
}

void MyProtocolManager::stop()
{
    if (m_udpSocket) {
        m_udpSocket->close();
        m_udpSocket->deleteLater();
        m_udpSocket = nullptr;
    }
}

bool MyProtocolManager::isListening() const { return m_udpSocket != nullptr; }
void MyProtocolManager::setAcceptNewerVersions(bool accept) { m_acceptNewer = accept; }
void MyProtocolManager::setCommandParameter(int command, double value) { m_commandParameters[command] = value; }
quint64 MyProtocolManager::receivedPackets() const { return m_receivedPackets; }
quint64 MyProtocolManager::lostPackets() const { return m_lostPackets; }
quint64 MyProtocolManager::errorPackets() const { return m_errorPackets; }
QString MyProtocolManager::lastSender() const { return m_lastSender; }

void MyProtocolManager::onReadyRead()
{
    while (m_udpSocket && m_udpSocket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_udpSocket->receiveDatagram();
        if (!datagram.isValid()) {
            continue;
        }
        if (!processDatagram(datagram.data())) {
            continue;
        }

        m_uavAddress = datagram.senderAddress();
        m_uavPort = static_cast<quint16>(datagram.senderPort());
        m_lastSender = m_uavAddress.toString() + ":" + QString::number(m_uavPort);
        m_receivedPackets++;
        emit packetReceived(m_receivedPackets, m_lostPackets);
    }
}

bool MyProtocolManager::processDatagram(const QByteArray &data)
{
    ProtocolFrame frame;
    const quint8 maxVersion = m_acceptNewer ? 255 : MyProtocol::VERSION_1;
    const MyProtocolParser::Status status = MyProtocolParser::parse(data, frame, maxVersion);
    if (status != MyProtocolParser::Status::Ok) {
        m_errorPackets++;
        emit packetError(m_errorPackets, MyProtocolParser::statusText(status));
        return false;
    }

    const int last = m_lastSequence.value(frame.sysid, -1);
    if (last >= 0) {
        const int expected = (last + 1) & 0xFFFF;
        const int lost = (frame.seq - expected) & 0xFFFF;
        if (lost > 0 && lost < 1000) {
            m_lostPackets += static_cast<quint64>(lost);
        }
    }
    m_lastSequence[frame.sysid] = frame.seq;
    emit frameChecked(frame.seq, frame.checksum, frame.msgid);

    switch (frame.msgid) {
    case MyProtocol::MSG_TELEMETRY: {
        TelemetryData telemetry;
        int extraBytes = 0;
        if (!MyProtocolParser::decodeTelemetry(frame.payload, telemetry, extraBytes)) {
            m_errorPackets++;
            emit packetError(m_errorPackets, MyProtocolParser::statusText(MyProtocolParser::Status::BadPayload));
            return false;
        }
        if (frame.version > MyProtocol::VERSION_1) {
            m_newerPackets++;
            emit newerVersionPacket(frame.version, extraBytes, m_newerPackets);
        }
        emit telemetryReceived(frame.sysid, telemetry.latitude, telemetry.longitude,
                               telemetry.baroAltitude, telemetry.gnssAltitude, telemetry.verticalSpeed);
        break;
    }
    case MyProtocol::MSG_HEARTBEAT:
        emit heartbeatReceived(frame.sysid, MyProtocolParser::decodeHeartbeat(frame.payload));
        break;
    case MyProtocol::MSG_COMMAND_ACK: {
        AckData ack;
        if (MyProtocolParser::decodeAck(frame.payload, ack)) {
            const bool accepted = ack.result == MyProtocol::ACK_ACCEPTED;
            emit ackReceived(ack.command, accepted);
            if (!accepted) {
                emit commandRejected(ack.command);
            }
        }
        break;
    }
    default:
        break;
    }
    return true;
}

void MyProtocolManager::transmitCommand(int command)
{
    if (!m_udpSocket || m_uavPort == 0) {
        emit errorOccurred("Команда не отправлена: адрес БПЛА неизвестен");
        return;
    }

    CommandData data;
    data.command = static_cast<quint8>(command);
    data.parameter = static_cast<float>(m_commandParameters.value(command, 0.0));

    const quint16 seq = m_sequence++;
    const QByteArray packet = MyProtocolParser::build(MyProtocol::VERSION_1, seq, kSystemId,
                                                      MyProtocol::MSG_COMMAND, MyProtocolParser::encodeCommand(data));
    if (m_udpSocket->writeDatagram(packet, m_uavAddress, m_uavPort) == -1) {
        emit errorOccurred("Ошибка отправки команды: " + m_udpSocket->errorString());
        return;
    }
    emit commandTransmitted(command, data.parameter, seq);
}
