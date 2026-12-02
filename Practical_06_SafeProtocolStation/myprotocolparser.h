#ifndef MYPROTOCOLPARSER_H
#define MYPROTOCOLPARSER_H

#include <QByteArray>
#include <QString>
#include "protocolheader.h"

struct ProtocolFrame
{
    quint8 version = 0;
    quint16 seq = 0;
    quint8 sysid = 0;
    quint8 msgid = 0;
    quint16 checksum = 0;
    QByteArray payload;
};

struct TelemetryData
{
    double latitude = 0.0;
    double longitude = 0.0;
    float baroAltitude = 0.0f;
    float gnssAltitude = 0.0f;
    float verticalSpeed = 0.0f;
    quint8 battery = 100;
};

struct CommandData
{
    quint8 command = 0;
    float parameter = 0.0f;
};

struct AckData
{
    quint8 command = 0;
    quint8 result = 0;
};

class MyProtocolParser
{
public:
    enum class Status { Ok, TooShort, BadMagic, UnsupportedVersion, BadLength, BadChecksum, BadPayload };

    static QByteArray build(quint8 version, quint16 seq, quint8 sysid, quint8 msgid, const QByteArray &payload);
    static Status parse(const QByteArray &data, ProtocolFrame &frame, quint8 maxVersion);
    static quint16 crc16(const QByteArray &data);

    static QByteArray encodeTelemetry(const TelemetryData &data, quint8 version);
    static bool decodeTelemetry(const QByteArray &payload, TelemetryData &data, int &extraBytes);
    static QByteArray encodeHeartbeat(quint8 status);
    static quint8 decodeHeartbeat(const QByteArray &payload);
    static QByteArray encodeCommand(const CommandData &command);
    static bool decodeCommand(const QByteArray &payload, CommandData &command);
    static QByteArray encodeAck(const AckData &ack);
    static bool decodeAck(const QByteArray &payload, AckData &ack);

    static QString statusText(Status status);
    static QString commandName(int command);

    static constexpr int TELEMETRY_V1_SIZE = 28;
    static constexpr int TELEMETRY_V2_SIZE = 29;
};

#endif
