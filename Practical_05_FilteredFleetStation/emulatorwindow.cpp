#include "emulatorwindow.h"
#include "uavsimulator.h"

#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QFormLayout>
#include <QVBoxLayout>
#include <QTimer>

EmulatorWindow::EmulatorWindow(quint8 systemId, quint16 localPort, quint16 targetPort, QWidget *parent)
    : QWidget(parent),
      m_targetPort(targetPort)
{
    m_simulator = new UavSimulator(systemId, localPort, this);

    setWindowTitle(QString("Эмулятор БПЛА sysid %1").arg(int(systemId)));
    resize(360, 200);

    m_spinSysid = new QSpinBox(this);
    m_spinSysid->setRange(1, 250);
    m_spinSysid->setValue(systemId);

    m_button = new QPushButton(this);
    m_state = new QLabel(this);
    m_counter = new QLabel("0", this);

    auto *form = new QFormLayout();
    form->addRow("System ID:", m_spinSysid);
    form->addRow("Локальный порт:", new QLabel(QString::number(m_simulator->localPort()), this));
    form->addRow("Получатель:", new QLabel(QString("127.0.0.1:%1").arg(m_targetPort), this));
    form->addRow("Отправлено пакетов:", m_counter);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(form);
    layout->addWidget(m_state);
    layout->addWidget(m_button);

    connect(m_button, &QPushButton::clicked, this, [this]() {
        if (m_simulator->isRunning()) {
            m_simulator->stop();
        } else {
            m_simulator->setSystemId(static_cast<quint8>(m_spinSysid->value()));
            m_simulator->start("127.0.0.1", m_targetPort);
        }
    });
    connect(m_simulator, &UavSimulator::runningChanged, this, &EmulatorWindow::updateState);

    m_refreshTimer = new QTimer(this);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        m_counter->setText(QString::number(m_simulator->sentPackets()));
    });
    m_refreshTimer->start(500);

    updateState(false);
    m_simulator->setSystemId(systemId);
    m_simulator->start("127.0.0.1", m_targetPort);
}

void EmulatorWindow::updateState(bool running)
{
    m_button->setText(running ? "Остановить" : "Запустить");
    m_spinSysid->setEnabled(!running);
    m_state->setText(running ? "Передаёт телеметрию 10 Гц" : "Остановлен");
    m_state->setStyleSheet(running ? "color: #3ee089; font-weight: bold;" : "color: #ff5c6c; font-weight: bold;");
}
