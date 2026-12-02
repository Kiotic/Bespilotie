#ifndef TELEMETRYHUB_H
#define TELEMETRYHUB_H

#include <QObject>

class TelemetryHub : public QObject
{
    Q_OBJECT

public:
    explicit TelemetryHub(QObject *parent = nullptr);
    quint64 publishedCount() const;

public slots:
    void publish(quint8 sysid, double lat, double lon, double alt);

signals:
    void broadcast(quint8 sysid, double lat, double lon, double alt);

private:
    quint64 m_publishedCount = 0;
};

#endif
