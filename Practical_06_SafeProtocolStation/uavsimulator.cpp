#include "uavsimulator.h"
#include "myprotocolparser.h"

#include <QNetworkDatagram>
#include <QHostAddress>
#include <QRandomGenerator>
#include <QtMath>
#include <cmath>

UavSimulator::UavSimulator(QObject *parent)
    : QObject(parent)
{
    m_udpSocket = new QUdpSocket(this);
    if (!m_udpSocket->bind(QHostAddress::LocalHost, 14551)) {
        m_udpSocket->bind(QHostAddress::LocalHost, 0);
    }
    connect(m_udpSocket, &QUdpSocket::readyRead, this, &UavSimulator::onReadyRead);

    m_timer = new QTimer(this);
    m_timer->setInterval(100);
    connect(m_timer, &QTimer::timeout, this, &UavSimulator::sendTelemetry);
}

void UavSimulator::start(const QString &targetAddress, quint16 targetPort)
{
    m_targetAddress = targetAddress;
    m_targetPort = targetPort;
    m_running = true;
    m_timer->start();
    emit runningChanged(true);
}

void UavSimulator::stop()
{
    m_timer->stop();
    m_running = false;
    emit runningChanged(false);
}

bool UavSimulator::isRunning() const { return m_running; }
quint16 UavSimulator::localPort() const { return m_udpSocket->localPort(); }
void UavSimulator::setProtocolVersion(int version) { m_protocolVersion = qBound(1, version, 2); }
void UavSimulator::setAckProbability(int percent) { m_ackProbability = qBound(0, percent, 100); }
void UavSimulator::setSensorFailure(bool failed) { m_sensorFailure = failed; }
void UavSimulator::setGnssFault(bool failed) { m_gnssFault = failed; }
void UavSimulator::corruptCoordinates(int packets) { m_corruptCoordinates += packets; }
void UavSimulator::altitudeJump() { m_altitudeJump = true; }
void UavSimulator::corruptNextPacket() { m_corruptNextPacket = true; }
void UavSimulator::skipPackets(int count) { m_packetsToSkip += count; }

void UavSimulator::sendTelemetry()
{
    updateFlight(m_timer->interval() / 1000.0);

    if (m_tick % 10 == 0) {
        const quint8 status = m_sensorFailure ? MyProtocol::STATUS_SENSOR_FAILURE : MyProtocol::STATUS_OK;
        sendPacket(MyProtocol::MSG_HEARTBEAT, MyProtocolParser::encodeHeartbeat(status));
    }
    m_tick++;

    auto noise = [](double amplitude) {
        return (QRandomGenerator::global()->generateDouble() - 0.5) * 2.0 * amplitude;
    };

    TelemetryData telemetry;
    telemetry.latitude = m_latitude;
    telemetry.longitude = m_longitude;
    telemetry.baroAltitude = static_cast<float>(qMax(0.0, m_altitude + noise(0.2)));
    telemetry.gnssAltitude = static_cast<float>(qMax(0.0, m_altitude + noise(0.8)) + (m_gnssFault ? 80.0 : 0.0));
    telemetry.verticalSpeed = static_cast<float>(m_verticalSpeed);
    telemetry.battery = static_cast<quint8>(m_battery);

    if (m_corruptCoordinates > 0) {
        telemetry.latitude = 999.0;
        m_corruptCoordinates--;
    }
    if (m_altitudeJump) {
        telemetry.baroAltitude += 800.0f;
        m_altitudeJump = false;
    }

    sendPacket(MyProtocol::MSG_TELEMETRY,
               MyProtocolParser::encodeTelemetry(telemetry, static_cast<quint8>(m_protocolVersion)));
}

void UavSimulator::updateFlight(double dt)
{
    switch (m_phase) {
    case Phase::Ground:
        m_targetAltitude = 0.0;
        break;
    case Phase::Climb:
        if (std::abs(m_targetAltitude - m_altitude) < 0.3) {
            m_phase = Phase::Hold;
        }
        break;
    case Phase::Hold:
        m_orbitAngle += 0.01;
        m_latitude = m_homeLatitude + 0.0015 * std::sin(m_orbitAngle);
        m_longitude = m_homeLongitude + 0.0025 * (std::cos(m_orbitAngle) - 1.0);
        break;
    case Phase::ReturnHome: {
        const double dLat = m_homeLatitude - m_latitude;
        const double dLon = m_homeLongitude - m_longitude;
        const double distance = std::sqrt(dLat * dLat + dLon * dLon);
        const double step = 0.00004;
        if (distance <= step) {
            m_latitude = m_homeLatitude;
            m_longitude = m_homeLongitude;
            m_targetAltitude = 0.0;
            m_phase = Phase::Descend;
        } else {
            m_latitude += dLat / distance * step;
            m_longitude += dLon / distance * step;
        }
        break;
    }
    case Phase::Descend:
        m_targetAltitude = 0.0;
        if (m_altitude < 0.05) {
            m_phase = Phase::Ground;
        }
        break;
    }

    const double desiredSpeed = qBound(-2.5, (m_targetAltitude - m_altitude) * 0.6, 4.0);
    const double maxChange = 1.5 * dt;
    m_verticalSpeed += qBound(-maxChange, desiredSpeed - m_verticalSpeed, maxChange);
    m_altitude += m_verticalSpeed * dt;
    if (m_altitude <= 0.0) {
        m_altitude = 0.0;
        m_verticalSpeed = qMax(0.0, m_verticalSpeed);
    }
    if (m_altitude > 0.5) {
        m_battery = qMax(0.0, m_battery - 0.02 * dt);
    }
}

void UavSimulator::sendPacket(quint8 msgid, const QByteArray &payload)
{
    if (m_packetsToSkip > 0) {
        m_packetsToSkip--;
        m_sequence++;
        return;
    }

    const quint16 seq = m_sequence++;
    QByteArray packet = MyProtocolParser::build(static_cast<quint8>(m_protocolVersion), seq, 1, msgid, payload);
    const quint16 checksum = static_cast<quint16>(static_cast<quint8>(packet.at(7))
                                                  | (static_cast<quint8>(packet.at(8)) << 8));

    if (m_corruptNextPacket && packet.size() > MyProtocol::HEADER_SIZE + 2) {
        const int index = MyProtocol::HEADER_SIZE + 2;
        packet[index] = static_cast<char>(~static_cast<quint8>(packet.at(index)));
        m_corruptNextPacket = false;
    }

    m_udpSocket->writeDatagram(packet, QHostAddress(m_targetAddress), m_targetPort);
    emit packetSent(seq, checksum, msgid);
}

void UavSimulator::onReadyRead()
{
    while (m_udpSocket->hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_udpSocket->receiveDatagram();
        if (!m_running || !datagram.isValid()) {
            continue;
        }

        ProtocolFrame frame;
        if (MyProtocolParser::parse(datagram.data(), frame, MyProtocol::VERSION_2) != MyProtocolParser::Status::Ok) {
            continue;
        }
        CommandData command;
        if (frame.msgid == MyProtocol::MSG_COMMAND && MyProtocolParser::decodeCommand(frame.payload, command)) {
            handleCommand(command.command, command.parameter);
        }
    }
}

void UavSimulator::handleCommand(int command, double parameter)
{
    const bool delivered = QRandomGenerator::global()->bounded(100) < m_ackProbability;
    if (!delivered) {
        emit commandReceived(command, parameter, false, false);
        return;
    }

    bool accepted = true;
    switch (command) {
    case MyProtocol::CMD_TAKEOFF:
        if (m_sensorFailure || !(parameter > 0.0 && parameter <= 500.0)) {
            accepted = false;
        } else {
            m_targetAltitude = parameter;
            m_phase = Phase::Climb;
        }
        break;
    case MyProtocol::CMD_LAND:
        m_phase = Phase::Descend;
        break;
    case MyProtocol::CMD_RETURN:
        m_phase = Phase::ReturnHome;
        break;
    default:
        accepted = false;
        break;
    }

    AckData ack;
    ack.command = static_cast<quint8>(command);
    ack.result = accepted ? MyProtocol::ACK_ACCEPTED : MyProtocol::ACK_REJECTED;
    sendPacket(MyProtocol::MSG_COMMAND_ACK, MyProtocolParser::encodeAck(ack));
    emit commandReceived(command, parameter, true, accepted);
}
