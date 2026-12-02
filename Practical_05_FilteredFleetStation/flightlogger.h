#ifndef FLIGHTLOGGER_H
#define FLIGHTLOGGER_H

#include <QObject>
#include <QDateTime>
#include <QString>
#include <QSet>
#include <vector>

struct LogRecord
{
    QDateTime timestamp;
    QString severity;
    quint8 sysid = 0;
    QString message;
};

class FlightLogger : public QObject
{
    Q_OBJECT

public:
    explicit FlightLogger(QObject *parent = nullptr);
    int recordCount() const;

public slots:
    void onTelemetry(quint8 sysid, double lat, double lon, double alt);
    void onVehicleLost(quint8 sysid);
    void onFault(quint8 sysid, const QString &reason);
    void onWarning(quint8 sysid, const QString &message);
    void onModeChanged(quint8 sysid, const QString &mode);
    void onCommand(int command, const QString &result);
    void saveToFile(const QString &path) const;

private:
    void write(const LogRecord &record);
    static QString csvField(const QString &text);

    std::vector<LogRecord> m_records;
    QSet<quint8> m_onlineVehicles;
};

#endif
