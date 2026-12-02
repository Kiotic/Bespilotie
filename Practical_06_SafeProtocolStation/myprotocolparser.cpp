#include "myprotocolparser.h"
#include <cstring>

namespace {

void putU8(QByteArray &b, quint8 v) { b.append(static_cast<char>(v)); }
void putU16(QByteArray &b, quint16 v) { putU8(b, v & 0xFF); putU8(b, (v >> 8) & 0xFF); }
void putU32(QByteArray &b, quint32 v) { putU16(b, v & 0xFFFF); putU16(b, (v >> 16) & 0xFFFF); }
void putU64(QByteArray &b, quint64 v) { putU32(b, v & 0xFFFFFFFFu); putU32(b, (v >> 32) & 0xFFFFFFFFu); }

void putFloat(QByteArray &b, float v)
{
    quint32 bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    putU32(b, bits);
}

void putDouble(QByteArray &b, double v)
{
    quint64 bits = 0;
    std::memcpy(&bits, &v, sizeof(bits));
    putU64(b, bits);
}

quint8 getU8(const QByteArray &b, int pos) { return static_cast<quint8>(b.at(pos)); }
quint16 getU16(const QByteArray &b, int pos) { return static_cast<quint16>(getU8(b, pos) | (getU8(b, pos + 1) << 8)); }
quint32 getU32(const QByteArray &b, int pos) { return getU16(b, pos) | (static_cast<quint32>(getU16(b, pos + 2)) << 16); }
quint64 getU64(const QByteArray &b, int pos) { return getU32(b, pos) | (static_cast<quint64>(getU32(b, pos + 4)) << 32); }

float getFloat(const QByteArray &b, int pos)
{
    const quint32 bits = getU32(b, pos);
    float v = 0;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

double getDouble(const QByteArray &b, int pos)
{
    const quint64 bits = getU64(b, pos);
    double v = 0;
    std::memcpy(&v, &bits, sizeof(v));
    return v;
}

const int kChecksumOffset = 7;

}

// CRC-16/CCITT-FALSE: полином 0x1021, начальное значение 0xFFFF
quint16 MyProtocolParser::crc16(const QByteArray &data)
{
    quint16 crc = 0xFFFF;
    for (int i = 0; i < data.size(); ++i) {
        crc ^= static_cast<quint16>(static_cast<quint8>(data.at(i)) << 8);
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<quint16>((crc << 1) ^ 0x1021) : static_cast<quint16>(crc << 1);
        }
    }
    return crc;
}

QByteArray MyProtocolParser::build(quint8 version, quint16 seq, quint8 sysid, quint8 msgid, const QByteArray &payload)
{
    QByteArray packet;
    putU8(packet, MyProtocol::MAGIC);
    putU8(packet, version);
    putU8(packet, static_cast<quint8>(payload.size()));
    putU16(packet, seq);
    putU8(packet, sysid);
    putU8(packet, msgid);
    putU16(packet, 0);
    packet.append(payload);

    const quint16 crc = crc16(packet);
    packet[kChecksumOffset] = static_cast<char>(crc & 0xFF);
    packet[kChecksumOffset + 1] = static_cast<char>((crc >> 8) & 0xFF);
    return packet;
}

MyProtocolParser::Status MyProtocolParser::parse(const QByteArray &data, ProtocolFrame &frame, quint8 maxVersion)
{
    if (data.size() < MyProtocol::HEADER_SIZE) {
        return Status::TooShort;
    }
    if (getU8(data, 0) != MyProtocol::MAGIC) {
        return Status::BadMagic;
    }
    const quint8 length = getU8(data, 2);
    if (data.size() != MyProtocol::HEADER_SIZE + length) {
        return Status::BadLength;
    }

    const quint16 received = getU16(data, kChecksumOffset);
    QByteArray copy = data;
    copy[kChecksumOffset] = 0;
    copy[kChecksumOffset + 1] = 0;
    if (crc16(copy) != received) {
        return Status::BadChecksum;
    }

    const quint8 version = getU8(data, 1);
    if (version == 0 || version > maxVersion) {
        return Status::UnsupportedVersion;
    }

    frame.version = version;
    frame.seq = getU16(data, 3);
    frame.sysid = getU8(data, 5);
    frame.msgid = getU8(data, 6);
    frame.checksum = received;
    frame.payload = data.mid(MyProtocol::HEADER_SIZE, length);
    return Status::Ok;
}

QByteArray MyProtocolParser::encodeTelemetry(const TelemetryData &data, quint8 version)
{
    QByteArray payload;
    putDouble(payload, data.latitude);
    putDouble(payload, data.longitude);
    putFloat(payload, data.baroAltitude);
    putFloat(payload, data.gnssAltitude);
    putFloat(payload, data.verticalSpeed);
    if (version >= MyProtocol::VERSION_2) {
        putU8(payload, data.battery);
    }
    return payload;
}

bool MyProtocolParser::decodeTelemetry(const QByteArray &payload, TelemetryData &data, int &extraBytes)
{
    if (payload.size() < TELEMETRY_V1_SIZE) {
        return false;
    }
    data.latitude = getDouble(payload, 0);
    data.longitude = getDouble(payload, 8);
    data.baroAltitude = getFloat(payload, 16);
    data.gnssAltitude = getFloat(payload, 20);
    data.verticalSpeed = getFloat(payload, 24);
    extraBytes = payload.size() - TELEMETRY_V1_SIZE;
    return true;
}

QByteArray MyProtocolParser::encodeHeartbeat(quint8 status)
{
    QByteArray payload;
    putU8(payload, status);
    return payload;
}

quint8 MyProtocolParser::decodeHeartbeat(const QByteArray &payload)
{
    return payload.isEmpty() ? MyProtocol::STATUS_OK : getU8(payload, 0);
}

QByteArray MyProtocolParser::encodeCommand(const CommandData &command)
{
    QByteArray payload;
    putU8(payload, command.command);
    putFloat(payload, command.parameter);
    return payload;
}

bool MyProtocolParser::decodeCommand(const QByteArray &payload, CommandData &command)
{
    if (payload.size() < 5) {
        return false;
    }
    command.command = getU8(payload, 0);
    command.parameter = getFloat(payload, 1);
    return true;
}

QByteArray MyProtocolParser::encodeAck(const AckData &ack)
{
    QByteArray payload;
    putU8(payload, ack.command);
    putU8(payload, ack.result);
    return payload;
}

bool MyProtocolParser::decodeAck(const QByteArray &payload, AckData &ack)
{
    if (payload.size() < 2) {
        return false;
    }
    ack.command = getU8(payload, 0);
    ack.result = getU8(payload, 1);
    return true;
}

QString MyProtocolParser::statusText(Status status)
{
    switch (status) {
    case Status::Ok: return "пакет корректен";
    case Status::TooShort: return "пакет короче заголовка";
    case Status::BadMagic: return "неверный маркер";
    case Status::UnsupportedVersion: return "неподдерживаемая версия протокола";
    case Status::BadLength: return "длина не совпадает с заголовком";
    case Status::BadChecksum: return "неверная контрольная сумма CRC-16";
    case Status::BadPayload: return "повреждённая полезная нагрузка";
    }
    return "неизвестная ошибка";
}

QString MyProtocolParser::commandName(int command)
{
    switch (command) {
    case MyProtocol::CMD_TAKEOFF: return "CMD_TAKEOFF";
    case MyProtocol::CMD_LAND: return "CMD_LAND";
    case MyProtocol::CMD_RETURN: return "CMD_RETURN";
    default: return QString("CMD %1").arg(command);
    }
}
