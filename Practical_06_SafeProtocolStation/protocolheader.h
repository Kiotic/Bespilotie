#ifndef PROTOCOLHEADER_H
#define PROTOCOLHEADER_H

#include <QtGlobal>

#pragma pack(push, 1)
struct ProtocolHeader
{
    quint8 magic;
    quint8 version;
    quint8 len;
    quint16 seq;
    quint8 sysid;
    quint8 msgid;
    quint16 checksum;
};
#pragma pack(pop)

namespace MyProtocol {

const quint8 MAGIC = 0xA7;
const quint8 VERSION_1 = 1;
const quint8 VERSION_2 = 2;
const int HEADER_SIZE = sizeof(ProtocolHeader);

const quint8 MSG_HEARTBEAT = 1;
const quint8 MSG_TELEMETRY = 2;
const quint8 MSG_COMMAND = 3;
const quint8 MSG_COMMAND_ACK = 4;

const int CMD_TAKEOFF = 1;
const int CMD_LAND = 2;
const int CMD_RETURN = 3;

const quint8 ACK_ACCEPTED = 0;
const quint8 ACK_REJECTED = 1;

const quint8 STATUS_OK = 0;
const quint8 STATUS_SENSOR_FAILURE = 1;

}

#endif
