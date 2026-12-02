#include "flightlogger.h"

#include <QFile>
#include <QTextStream>

FlightLogger::FlightLogger(QObject *parent)
    : QObject(parent)
{
}

int FlightLogger::recordCount() const
{
    return static_cast<int>(m_records.size());
}

void FlightLogger::onTelemetry(quint8 sysid, double lat, double lon, double alt)
{
    if (m_onlineVehicles.contains(sysid)) {
        return;
    }
    m_onlineVehicles.insert(sysid);
    write({QDateTime::currentDateTime(), "info", sysid,
           QString("Аппарат на связи: %1, %2, высота %3 м")
               .arg(lat, 0, 'f', 6)
               .arg(lon, 0, 'f', 6)
               .arg(alt, 0, 'f', 1)});
}

void FlightLogger::onVehicleLost(quint8 sysid)
{
    onFault(sysid, "Связь потеряна: нет пакетов более 3 с");
}

void FlightLogger::onFault(quint8 sysid, const QString &reason)
{
    m_onlineVehicles.remove(sysid);
    write({QDateTime::currentDateTime(), "critical", sysid, reason});
}

void FlightLogger::onWarning(quint8 sysid, const QString &message)
{
    write({QDateTime::currentDateTime(), "warning", sysid, message});
}

void FlightLogger::onModeChanged(quint8 sysid, const QString &mode)
{
    write({QDateTime::currentDateTime(), "info", sysid, "Режим полёта: " + mode});
}

void FlightLogger::onCommand(int command, const QString &result)
{
    write({QDateTime::currentDateTime(), "info", 0, QString("Команда %1: %2").arg(command).arg(result)});
}

void FlightLogger::saveToFile(const QString &path) const
{
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }

    file.write("\xEF\xBB\xBF");
    QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    out.setCodec("UTF-8");
#endif
    out << "время;серьёзность;sysid;сообщение\n";
    for (const LogRecord &record : m_records) {
        out << record.timestamp.toString("yyyy-MM-dd hh:mm:ss.zzz") << ';'
            << record.severity << ';'
            << static_cast<int>(record.sysid) << ';'
            << csvField(record.message) << '\n';
    }
}

void FlightLogger::write(const LogRecord &record)
{
    m_records.push_back(record);
}

QString FlightLogger::csvField(const QString &text)
{
    if (!text.contains(';') && !text.contains('"') && !text.contains('\n')) {
        return text;
    }
    QString escaped = text;
    escaped.replace("\"", "\"\"");
    return "\"" + escaped + "\"";
}
