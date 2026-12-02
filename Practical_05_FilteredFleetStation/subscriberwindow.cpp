#include "subscriberwindow.h"
#include "telemetrysubscriber.h"
#include "telemetrypublisher.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QVBoxLayout>
#include <QTime>

SubscriberWindow::SubscriberWindow(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle("Внешний клиент телеметрии (подписчик uav/#)");
    resize(820, 260);

    m_status = new QLabel(this);
    m_table = new QTableWidget(0, 4, this);
    m_table->setHorizontalHeaderLabels({"Топик", "Источник", "Получено", "Последнее сообщение"});
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(m_status);
    layout->addWidget(m_table);

    m_subscriber = new TelemetrySubscriber(TelemetryPublisher::EXTERNAL_CLIENT_PORT, true, this);
    m_status->setText(m_subscriber->isListening()
                          ? QString("Слушаю UDP 127.0.0.1:%1 (и MQTT uav/#, если доступен брокер)")
                                .arg(TelemetryPublisher::EXTERNAL_CLIENT_PORT)
                          : QString("Порт %1 занят — подписчик уже запущен?")
                                .arg(TelemetryPublisher::EXTERNAL_CLIENT_PORT));

    connect(m_subscriber, &TelemetrySubscriber::messageReceived, this, &SubscriberWindow::onMessage);
    connect(m_subscriber, &TelemetrySubscriber::statusChanged, m_status, &QLabel::setText);
}

void SubscriberWindow::onMessage(const QString &source, const QString &topic, const QByteArray &payload)
{
    if (!m_rows.contains(topic)) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        for (int column = 0; column < 4; ++column) {
            m_table->setItem(row, column, new QTableWidgetItem());
        }
        m_table->item(row, 0)->setText(topic);
        m_rows.insert(topic, row);
    }
    const int row = m_rows.value(topic);
    m_table->item(row, 1)->setText(source);
    m_table->item(row, 2)->setText(QString::number(++m_counts[topic]));
    m_table->item(row, 3)->setText(QTime::currentTime().toString("hh:mm:ss  ") + QString::fromUtf8(payload));
}
