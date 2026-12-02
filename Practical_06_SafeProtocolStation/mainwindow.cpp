#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "myprotocolmanager.h"
#include "myprotocolparser.h"
#include "telemetrymodel.h"
#include "commandtracker.h"
#include "uavsimulator.h"
#include "statediagramwidget.h"

#include <QTimer>
#include <QTime>
#include <QMessageBox>
#include <QStatusBar>
#include <QVBoxLayout>
#include <QListWidgetItem>

namespace {
const quint16 kListenPort = 14540;
const QColor kGreen(62, 224, 137);
const QColor kYellow(255, 196, 72);
const QColor kRed(255, 92, 108);
const QColor kBlue(58, 160, 255);
const QColor kGray(150, 160, 185);
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    m_protocol = new MyProtocolManager(this);
    m_model = new TelemetryModel(this);
    m_stateMachine = new FlightStateMachine(this);
    m_linkMonitor = new LinkMonitor(this);
    m_tracker = new CommandTracker(this);
    m_simulator = new UavSimulator(this);

    m_diagram = new StateDiagramWidget(ui->stateContainer);
    auto *diagramLayout = new QVBoxLayout(ui->stateContainer);
    diagramLayout->setContentsMargins(0, 0, 0, 0);
    diagramLayout->addWidget(m_diagram);

    m_linkTimer = new QTimer(this);
    m_linkTimer->setInterval(250);
    m_trackerTimer = new QTimer(this);
    m_trackerTimer->setInterval(100);
    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setInterval(500);

    setupConnections();

    m_linkTimer->start();
    m_trackerTimer->start();
    m_refreshTimer->start();

    onModeChanged(m_stateMachine->mode());
    onLinkStateChanged(m_linkMonitor->state());
    ui->btnStopLink->setEnabled(false);
    ui->btnSimStop->setEnabled(false);
    addLog("info", 0, "Станция запущена: режим Idle, связь Lost, команды заблокированы");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupConnections()
{
    connect(m_protocol, &MyProtocolManager::telemetryReceived, m_model, &TelemetryModel::onTelemetry);
    connect(m_protocol, &MyProtocolManager::heartbeatReceived, m_model, &TelemetryModel::onHeartbeat);
    connect(m_protocol, &MyProtocolManager::packetReceived, m_linkMonitor, &LinkMonitor::onPacketReceived);
    connect(m_linkTimer, &QTimer::timeout, m_linkMonitor, &LinkMonitor::check);

    connect(m_tracker, &CommandTracker::commandSent, m_protocol, &MyProtocolManager::transmitCommand);
    connect(m_tracker, &CommandTracker::resendCommand, m_protocol, &MyProtocolManager::transmitCommand);
    connect(m_trackerTimer, &QTimer::timeout, m_tracker, &CommandTracker::checkPending);
    connect(m_protocol, &MyProtocolManager::ackReceived, m_tracker, &CommandTracker::onAckReceived);
    connect(m_protocol, &MyProtocolManager::commandRejected, m_stateMachine, &FlightStateMachine::onCommandFailed);
    connect(m_tracker, &CommandTracker::commandTimedOut, m_stateMachine, &FlightStateMachine::onCommandFailed);

    connect(m_model, &TelemetryModel::fault_detected, m_stateMachine, [this](quint8, const QString &) {
        m_stateMachine->requestTransition(FlightMode::Fault);
    });
    connect(m_model, &TelemetryModel::telemetryChanged, m_stateMachine,
            [this](quint8, double, double, double altitude, double, double) {
                m_stateMachine->onAltitude(altitude);
            });

    connect(m_stateMachine, &FlightStateMachine::modeChanged, this, &MainWindow::onModeChanged);
    connect(m_stateMachine, &FlightStateMachine::modeChanged, m_diagram, &StateDiagramWidget::onModeChanged);
    connect(m_stateMachine, &FlightStateMachine::transitionRejected, this, &MainWindow::onTransitionRejected);
    connect(m_stateMachine, &FlightStateMachine::transitionRejected, m_diagram, &StateDiagramWidget::onTransitionRejected);
    connect(m_linkMonitor, &LinkMonitor::linkStateChanged, this, &MainWindow::onLinkStateChanged);

    connect(m_model, &TelemetryModel::telemetryChanged, this, &MainWindow::onTelemetryChanged);
    connect(m_model, &TelemetryModel::telemetryRejected, this, &MainWindow::onTelemetryRejected);
    connect(m_model, &TelemetryModel::consistencyChanged, this, &MainWindow::onConsistencyChanged);
    connect(m_model, &TelemetryModel::quarantineChanged, this, &MainWindow::onQuarantineChanged);
    connect(m_model, &TelemetryModel::fault_detected, this, &MainWindow::onFaultDetected);
    connect(m_model, &TelemetryModel::uavStatusChanged, this, &MainWindow::onUavStatusChanged);

    connect(m_protocol, &MyProtocolManager::packetReceived, this, &MainWindow::onPacketReceived);
    connect(m_protocol, &MyProtocolManager::packetError, this, &MainWindow::onPacketError);
    connect(m_protocol, &MyProtocolManager::newerVersionPacket, this, &MainWindow::onNewerVersionPacket);
    connect(m_protocol, &MyProtocolManager::frameChecked, this, &MainWindow::onFrameChecked);
    connect(m_protocol, &MyProtocolManager::commandTransmitted, this, &MainWindow::onCommandTransmitted);
    connect(m_protocol, &MyProtocolManager::ackReceived, this, &MainWindow::onAckReceived);
    connect(m_protocol, &MyProtocolManager::errorOccurred, this, [this](const QString &message) {
        addLog("warning", 0, message);
        statusBar()->showMessage(message, 5000);
    });
    connect(m_tracker, &CommandTracker::resendCommand, this, &MainWindow::onCommandResend);
    connect(m_tracker, &CommandTracker::commandConfirmed, this, &MainWindow::onCommandConfirmed);
    connect(m_tracker, &CommandTracker::commandTimedOut, this, &MainWindow::onCommandTimedOut);

    connect(m_simulator, &UavSimulator::packetSent, this, &MainWindow::onSimulatorPacketSent);
    connect(m_simulator, &UavSimulator::commandReceived, this, &MainWindow::onSimulatorCommand);
    connect(m_simulator, &UavSimulator::runningChanged, this, &MainWindow::onSimulatorRunningChanged);
    connect(m_refreshTimer, &QTimer::timeout, this, &MainWindow::refreshCounters);

    connect(ui->btnStartLink, &QPushButton::clicked, this, &MainWindow::onStartLinkClicked);
    connect(ui->btnStopLink, &QPushButton::clicked, this, &MainWindow::onStopLinkClicked);
    connect(ui->btnArm, &QPushButton::clicked, this, &MainWindow::onArmClicked);
    connect(ui->btnTakeoff, &QPushButton::clicked, this, &MainWindow::onTakeoffClicked);
    connect(ui->btnLand, &QPushButton::clicked, this, &MainWindow::onLandClicked);
    connect(ui->btnStop, &QPushButton::clicked, this, &MainWindow::onStopClicked);
    connect(ui->btnReset, &QPushButton::clicked, this, &MainWindow::onResetClicked);
    connect(ui->checkAcceptNewer, &QCheckBox::toggled, m_protocol, &MyProtocolManager::setAcceptNewerVersions);

    connect(ui->btnSimStart, &QPushButton::clicked, this, [this]() {
        m_simulator->start("127.0.0.1", kListenPort);
    });
    connect(ui->btnSimStop, &QPushButton::clicked, m_simulator, &UavSimulator::stop);
    connect(ui->spinAckProbability, QOverload<int>::of(&QSpinBox::valueChanged),
            m_simulator, &UavSimulator::setAckProbability);
    connect(ui->btnCorruptCoords, &QPushButton::clicked, this, [this]() {
        m_simulator->corruptCoordinates(1);
        addLog("info", 1, "Эмулятор: следующий пакет с широтой 999.0");
    });
    connect(ui->btnCorruptCoords3, &QPushButton::clicked, this, [this]() {
        m_simulator->corruptCoordinates(3);
        addLog("info", 1, "Эмулятор: три пакета подряд с широтой 999.0");
    });
    connect(ui->btnAltitudeJump, &QPushButton::clicked, this, [this]() {
        m_simulator->altitudeJump();
        addLog("info", 1, "Эмулятор: скачок высоты +800 м за один тик");
    });
    connect(ui->btnCorruptPacket, &QPushButton::clicked, this, [this]() {
        m_simulator->corruptNextPacket();
        addLog("info", 1, "Эмулятор: в следующем пакете инвертирован байт полезной нагрузки");
    });
    connect(ui->btnSkipPackets, &QPushButton::clicked, this, [this]() {
        m_simulator->skipPackets(3);
        addLog("info", 1, "Эмулятор: следующие 3 пакета не будут отправлены");
    });
    connect(ui->checkVersion2, &QCheckBox::toggled, this, [this](bool on) {
        m_simulator->setProtocolVersion(on ? 2 : 1);
        m_versionLogged = false;
        addLog("info", 1, QString("Эмулятор: протокол версии %1").arg(on ? 2 : 1));
    });
    connect(ui->checkGnssFault, &QCheckBox::toggled, this, [this](bool on) {
        m_simulator->setGnssFault(on);
        addLog("info", 1, on ? "Эмулятор: GNSS-высота смещена на +80 м" : "Эмулятор: GNSS-высота исправна");
    });
    connect(ui->checkSensorFault, &QCheckBox::toggled, this, [this](bool on) {
        m_simulator->setSensorFailure(on);
        addLog("info", 1, on ? "Эмулятор: отказ сенсора" : "Эмулятор: сенсор исправен");
    });
}

bool MainWindow::confirmIfDegraded(const QString &commandName)
{
    if (m_linkMonitor->state() != LinkState::Degraded) {
        return true;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this, "Канал деградирует",
        "Канал связи деградирует: пакеты задерживаются.\nВсё равно отправить команду «" + commandName + "»?",
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    return answer == QMessageBox::Yes;
}

void MainWindow::onStartLinkClicked()
{
    if (m_protocol->start(kListenPort)) {
        ui->btnStartLink->setEnabled(false);
        ui->btnStopLink->setEnabled(true);
        addLog("info", 0, QString("UDP-порт %1 открыт, ожидание пакетов").arg(kListenPort));
    }
}

void MainWindow::onStopLinkClicked()
{
    m_protocol->stop();
    ui->btnStartLink->setEnabled(true);
    ui->btnStopLink->setEnabled(false);
    addLog("info", 0, "UDP-порт закрыт оператором");
}

void MainWindow::onArmClicked()
{
    if (!confirmIfDegraded("Arm")) {
        return;
    }
    m_stateMachine->requestTransition(FlightMode::Armed);
}

void MainWindow::onTakeoffClicked()
{
    if (!confirmIfDegraded("Взлёт")) {
        return;
    }
    const double altitude = ui->spinTakeoffAltitude->value();
    const bool linkOk = m_linkMonitor->state() == LinkState::Normal;
    const bool navOk = m_model->isNavigationValid();

    m_stateMachine->setTakeoffTarget(altitude);
    if (m_stateMachine->requestTransition(FlightMode::Takeoff, linkOk, navOk)) {
        m_protocol->setCommandParameter(MyProtocol::CMD_TAKEOFF, altitude);
        m_tracker->sendCommand(MyProtocol::CMD_TAKEOFF);
    }
}

void MainWindow::onLandClicked()
{
    if (!confirmIfDegraded("Посадка")) {
        return;
    }
    if (m_stateMachine->requestTransition(FlightMode::Land)) {
        m_tracker->sendCommand(MyProtocol::CMD_LAND);
    }
}

void MainWindow::onStopClicked()
{
    if (!confirmIfDegraded("Стоп")) {
        return;
    }
    if (m_stateMachine->requestTransition(FlightMode::Return)) {
        m_tracker->sendCommand(MyProtocol::CMD_RETURN);
    }
}

void MainWindow::onResetClicked()
{
    m_linkLossDialogShown = false;
    setStatus("Сброс: флаг первой аварии снят", kGray);
    addLog("info", 0, "Сброс: следующая потеря связи снова покажет диалог");
}

void MainWindow::onModeChanged(FlightMode mode)
{
    const QColor color = StateDiagramWidget::modeColor(mode);
    setPill(ui->labelMode, "Режим: " + FlightStateMachine::modeName(mode), color,
            mode == FlightMode::Armed ? QColor(20, 20, 20) : QColor(Qt::white));
    ui->labelTransition->setText("Текущий режим: " + FlightStateMachine::modeName(mode));
    addLog(mode == FlightMode::Fault ? "critical" : "info", m_lastSysid,
           "Режим полёта: " + FlightStateMachine::modeName(mode));
    updateCommandButtons();
}

void MainWindow::onTransitionRejected(FlightMode, FlightMode, const QString &reason)
{
    setStatus("Отклонено: " + reason, kRed);
    addLog("warning", m_lastSysid, "Команда отклонена моделью состояний: " + reason);
}

void MainWindow::onLinkStateChanged(LinkState state)
{
    switch (state) {
    case LinkState::Normal:
        setPill(ui->labelLinkState, "Связь: Normal", QColor(31, 157, 97));
        addLog("info", m_lastSysid, m_everConnected ? "Связь восстановлена" : "Связь установлена");
        m_everConnected = true;
        break;
    case LinkState::Degraded:
        setPill(ui->labelLinkState, "Канал деградирует", QColor(210, 160, 40), QColor(20, 20, 20));
        addLog("warning", m_lastSysid, "Канал деградирует: нет пакетов более 1 с");
        break;
    case LinkState::Lost:
        setPill(ui->labelLinkState, "Связь потеряна", QColor(216, 58, 79));
        if (m_everConnected) {
            addLog("critical", m_lastSysid, "Связь потеряна: нет пакетов более 3 с, команды заблокированы");
            if (!m_linkLossDialogShown) {
                m_linkLossDialogShown = true;
                QMessageBox::warning(this, "Связь потеряна",
                                     "Нет пакетов от БПЛА более 3 секунд.\n"
                                     "Команды «Взлёт», «Посадка», «Стоп» заблокированы.\n\n"
                                     "Повторные потери будут записываться только в журнал.");
            }
        }
        break;
    case LinkState::Recovering:
        setPill(ui->labelLinkState, "Восстановление, проверка данных", kBlue);
        addLog("info", m_lastSysid, "Связь восстанавливается: проверка актуальности данных");
        break;
    }
    updateCommandButtons();
}

void MainWindow::updateCommandButtons()
{
    const bool lost = m_linkMonitor->state() == LinkState::Lost;
    const bool fault = m_stateMachine->mode() == FlightMode::Fault;
    ui->btnArm->setEnabled(!lost && !fault);
    ui->btnTakeoff->setEnabled(!lost && !fault);
    ui->btnStop->setEnabled(!lost && !fault);
    ui->btnLand->setEnabled(!lost);
}

void MainWindow::onTelemetryChanged(quint8 sysid, double lat, double lon, double altitude,
                                    double gnssAltitude, double verticalSpeed)
{
    m_lastSysid = sysid;
    ui->labelLatitude->setText(QString::number(lat, 'f', 7));
    ui->labelLongitude->setText(QString::number(lon, 'f', 7));
    ui->labelAltitude->setText(QString::number(altitude, 'f', 1) + " м");
    ui->labelGnssAltitude->setText(QString::number(gnssAltitude, 'f', 1) + " м");
    ui->labelAltDiff->setText(QString::number(altitude - gnssAltitude, 'f', 1) + " м");
    ui->labelVerticalSpeed->setText(QString::number(verticalSpeed, 'f', 2) + " м/с");
}

void MainWindow::onTelemetryRejected(quint8 sysid, const QString &reason, quint64 total)
{
    ui->labelRejected->setText(QString::number(total));
    addLog("warning", sysid, "Пакет отклонён валидатором: " + reason);
}

void MainWindow::onConsistencyChanged(quint8 sysid, bool consistent, double difference)
{
    if (consistent) {
        ui->labelAltDiff->setStyleSheet("color: #3ee089;");
        addLog("info", sysid, "Барометр и GNSS снова согласованы");
    } else {
        ui->labelAltDiff->setStyleSheet("color: #ff5c6c; font-weight: bold;");
        addLog("warning", sysid, QString("Несогласованность источников: барометр − GNSS = %1 м (порог 50 м)")
                                     .arg(difference, 0, 'f', 1));
    }
}

void MainWindow::onQuarantineChanged(quint8 sysid, bool active, const QString &reason)
{
    addLog(active ? "critical" : "info", sysid,
           (active ? "Источник в карантине: " : "Карантин снят: ") + reason);
    refreshCounters();
}

void MainWindow::onFaultDetected(quint8 sysid, const QString &reason)
{
    addLog("critical", sysid, "Авария: " + reason);
}

void MainWindow::onUavStatusChanged(quint8 sysid, bool healthy)
{
    ui->labelUavStatus->setText(healthy ? "исправен" : "ОТКАЗ СЕНСОРА");
    ui->labelUavStatus->setStyleSheet(healthy ? "color: #3ee089;" : "color: #ff5c6c; font-weight: bold;");
    if (healthy) {
        addLog("info", sysid, "Борт сообщает: сенсоры исправны");
    }
}

void MainWindow::onPacketReceived(quint64 received, quint64 lost)
{
    ui->labelPackets->setText(QString("Принято: %1 | Потеряно: %2").arg(received).arg(lost));
    ui->labelSender->setText(m_protocol->lastSender());
}

void MainWindow::onPacketError(quint64 errors, const QString &reason)
{
    ui->labelErrors->setText(QString::number(errors));
    QElapsedTimer &timer = m_errorLogThrottle[reason];
    if (!timer.isValid() || timer.elapsed() > 2000) {
        timer.start();
        addLog("warning", 0, "Пакет отбракован: " + reason);
    }
}

void MainWindow::onNewerVersionPacket(int version, int extraBytes, quint64 count)
{
    ui->labelVersion->setText(QString("v%1: %2 шт., лишних байт %3 — проигнорированы")
                                  .arg(version).arg(count).arg(extraBytes));
    if (!m_versionLogged) {
        m_versionLogged = true;
        addLog("info", m_lastSysid, QString("Получен пакет версии %1: известные поля прочитаны, %2 лишних байт пропущено")
                                        .arg(version).arg(extraBytes));
    }
}

void MainWindow::onSimulatorPacketSent(quint16 seq, quint16 checksum, quint8 msgid)
{
    if (msgid != MyProtocol::MSG_TELEMETRY) {
        return;
    }
    m_simulatorChecksums.insert(seq, checksum);
    if (m_simulatorChecksums.size() > 200) {
        m_simulatorChecksums.clear();
    }
}

void MainWindow::onFrameChecked(quint16 seq, quint16 checksum, quint8 msgid)
{
    if (msgid != MyProtocol::MSG_TELEMETRY || !m_simulatorChecksums.contains(seq)) {
        return;
    }
    const quint16 simulatorChecksum = m_simulatorChecksums.value(seq);
    auto hex = [](quint16 value) { return QString("0x%1").arg(value, 4, 16, QChar('0')).toUpper().replace("0X", "0x"); };
    ui->labelCrcSim->setText(QString("seq %1 · CRC %2").arg(seq).arg(hex(simulatorChecksum)));
    ui->labelCrcGcs->setText(QString("seq %1 · CRC %2").arg(seq).arg(hex(checksum)));
    const bool match = simulatorChecksum == checksum;
    ui->labelCrcMatch->setText(match ? "совпадают ✓" : "НЕ совпадают");
    ui->labelCrcMatch->setStyleSheet(match ? "color: #3ee089; font-weight: bold;" : "color: #ff5c6c; font-weight: bold;");
}

void MainWindow::onCommandTransmitted(int command, double parameter, quint16 seq)
{
    QString text = QString("→ %1").arg(MyProtocolParser::commandName(command));
    if (command == MyProtocol::CMD_TAKEOFF) {
        text += QString(" (%1 м)").arg(parameter, 0, 'f', 0);
    }
    text += QString(", seq %1, попытка %2 из %3").arg(seq).arg(m_tracker->attempt(command)).arg(CommandTracker::MAX_ATTEMPTS);
    addCommandRecord(text, kYellow);
    setStatus(QString("Ожидание CMD_ACK: %1, попытка %2 из %3")
                  .arg(MyProtocolParser::commandName(command))
                  .arg(m_tracker->attempt(command))
                  .arg(CommandTracker::MAX_ATTEMPTS), kYellow);
}

void MainWindow::onCommandResend(int command)
{
    addLog("warning", m_lastSysid, QString("Нет CMD_ACK на %1 за 1 с — повторная отправка")
                                       .arg(MyProtocolParser::commandName(command)));
}

void MainWindow::onCommandConfirmed(int command)
{
    addLog("info", m_lastSysid, MyProtocolParser::commandName(command) + ": подтверждение получено");
}

void MainWindow::onCommandTimedOut(int command, const QString &reason)
{
    const QString text = QString("%1: %2 после %3 попыток")
                             .arg(MyProtocolParser::commandName(command), reason)
                             .arg(CommandTracker::MAX_ATTEMPTS);
    setStatus(text, kRed);
    addCommandRecord("✗ " + text, kRed);
    addLog("critical", m_lastSysid, text);
}

void MainWindow::onAckReceived(int command, bool accepted)
{
    const QString text = QString("%1: %2").arg(MyProtocolParser::commandName(command),
                                               accepted ? "команда принята бортом" : "команда отклонена бортом");
    setStatus(text, accepted ? kGreen : kRed);
    addCommandRecord(QString(accepted ? "✓ " : "✗ ") + text, accepted ? kGreen : kRed);
    if (!accepted) {
        addLog("warning", m_lastSysid, text);
    }
}

void MainWindow::onSimulatorCommand(int command, double, bool delivered, bool accepted)
{
    addCommandRecord(QString("   борт: %1 %2")
                         .arg(MyProtocolParser::commandName(command))
                         .arg(!delivered ? "— потеряна в канале (ответа не будет)"
                                         : accepted ? "— получена, CMD_ACK отправлен"
                                                    : "— получена, отклонена"),
                     delivered ? kGray : QColor(200, 120, 120));
}

void MainWindow::onSimulatorRunningChanged(bool running)
{
    ui->btnSimStart->setEnabled(!running);
    ui->btnSimStop->setEnabled(running);
    ui->labelSimState->setText(running ? "Передаёт телеметрию 10 Гц, heartbeat 1 Гц" : "Остановлен");
    ui->labelSimState->setStyleSheet(running ? "color: #3ee089; font-weight: bold;" : "color: #ff5c6c; font-weight: bold;");
    addLog(running ? "info" : "warning", 1, running ? "Эмулятор запущен" : "Эмулятор остановлен");
}

void MainWindow::refreshCounters()
{
    ui->labelIgnored->setText(QString::number(m_model->ignoredPackets()));
    if (m_model->isQuarantined(m_lastSysid)) {
        ui->labelDataTrust->setText(QString("Данные недоверенные (карантин %1 с)")
                                        .arg(m_model->quarantineSecondsLeft(m_lastSysid)));
        ui->labelDataTrust->setStyleSheet("color: #ff5c6c; font-weight: bold;");
    } else if (m_model->isNavigationValid()) {
        ui->labelDataTrust->setText("доверенные");
        ui->labelDataTrust->setStyleSheet("color: #3ee089;");
    } else {
        ui->labelDataTrust->setText("нет актуальных данных");
        ui->labelDataTrust->setStyleSheet("color: #ffc448;");
    }
}

void MainWindow::addLog(const QString &severity, quint8 sysid, const QString &text)
{
    QColor color = kGray;
    if (severity == "warning") {
        color = kYellow;
    } else if (severity == "critical") {
        color = kRed;
    }
    auto *item = new QListWidgetItem(QString("[%1] %2 sysid=%3  %4")
                                         .arg(QTime::currentTime().toString("hh:mm:ss.zzz"))
                                         .arg(severity.toUpper(), -8)
                                         .arg(int(sysid))
                                         .arg(text));
    item->setForeground(color);
    ui->listLog->addItem(item);
    while (ui->listLog->count() > 300) {
        delete ui->listLog->takeItem(0);
    }
    ui->listLog->scrollToBottom();
}

void MainWindow::addCommandRecord(const QString &text, const QColor &color)
{
    auto *item = new QListWidgetItem(QString("[%1] %2").arg(QTime::currentTime().toString("hh:mm:ss.zzz"), text));
    item->setForeground(color);
    ui->listCommandLog->addItem(item);
    while (ui->listCommandLog->count() > 200) {
        delete ui->listCommandLog->takeItem(0);
    }
    ui->listCommandLog->scrollToBottom();
}

void MainWindow::setPill(QLabel *label, const QString &text, const QColor &background, const QColor &foreground)
{
    label->setText(text);
    label->setStyleSheet(QString("background: %1; color: %2; font-weight: bold; border-radius: 10px; padding: 5px 14px;")
                             .arg(background.name(), foreground.name()));
}

void MainWindow::setStatus(const QString &text, const QColor &color)
{
    ui->labelCommandStatus->setText(text);
    ui->labelCommandStatus->setStyleSheet(QString("color: %1; font-weight: bold;").arg(color.name()));
}
