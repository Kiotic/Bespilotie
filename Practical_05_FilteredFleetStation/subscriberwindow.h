#ifndef SUBSCRIBERWINDOW_H
#define SUBSCRIBERWINDOW_H

#include <QWidget>
#include <QMap>

class TelemetrySubscriber;
class QTableWidget;
class QLabel;

class SubscriberWindow : public QWidget
{
    Q_OBJECT

public:
    explicit SubscriberWindow(QWidget *parent = nullptr);

private slots:
    void onMessage(const QString &source, const QString &topic, const QByteArray &payload);

private:
    TelemetrySubscriber *m_subscriber = nullptr;
    QTableWidget *m_table = nullptr;
    QLabel *m_status = nullptr;
    QMap<QString, int> m_rows;
    QMap<QString, int> m_counts;
};

#endif
