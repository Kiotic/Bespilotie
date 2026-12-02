#include "mainwindow.h"
#include "ui_mainwindow.h"

#include "telemetrymodel.h"
#include "mavlinkmanager.h"
#include "mavlinkmessageparser.h"
#include "uavsimulator.h"
#include "fleetregistry.h"
#include "telemetryhub.h"
#include "flightlogger.h"
#include "telemetrypublisher.h"
#include "telemetrysubscriber.h"
#include "mapprovider.h"

#include <QTimer>
#include <QTime>
#include <QMessageBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStatusBar>
#include <QPainter>
#include <QVBoxLayout>
#include <QHeaderView>
#include <QListWidgetItem>
#include <QTableWidgetItem>
#include <QGraphicsScene>
#include <QGraphicsEllipseItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsSimpleTextItem>
#include <QResizeEvent>
#include <QStyle>
#include <QDateTime>
#include <algorithm>

namespace {
const quint16 kListenPort = 14540;
const QColor kGreen(62, 224, 137);
const QColor kYellow(255, 196, 72);
const QColor kRed(255, 92, 108);
const QColor kBlue(58, 208, 255);
const QColor kGray(150, 160, 185);
const QColor kViolet(177, 140, 255);
const double kMapCenterLat = 55.7552;
const double kMapCenterLon = 37.6216;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    m_clock.start();

    m_telemetryModel = new TelemetryModel(this);
    m_mavlinkManager = new MavlinkManager(m_telemetryModel, this);
    m_fleetRegistry = new FleetRegistry(this);
    m_telemetryHub = new TelemetryHub(this);
    m_flightLogger = new FlightLogger(this);
    m_publisher = new TelemetryPublisher(this);
    m_monitor = new TelemetrySubscriber(TelemetryPublisher::MONITOR_PORT, false, this);

    m_fleetTimer = new QTimer(this);
    m_fleetTimer->setInterval(1000);

    m_offlineProvider = std::make_unique<OfflineTileProvider>();
    m_networkProvider = new NetworkTileProvider(this);
    m_providers = { m_offlineProvider.get(), m_networkProvider };
    m_mapProvider = m_providers.first();

    setupChart();
    setupMap();
    setupEmulators();
    setupConnections();
    updateSeriesEmphasis();

    ui->tableFleet->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    ui->tableFleet->verticalHeader()->setVisible(false);
    ui->tableFleet->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableFleet->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableFleet->setSelectionMode(QAbstractItemView::SingleSelection);

    setPill(ui->labelLinkStatus, "Связь отсутствует", "#d83a4f");
    ui->btnStopLink->setEnabled(false);
    setCommandsEnabled(false);

    m_fleetTimer->start();
    m_publisher->start();
    addLog("info", 0, "Станция запущена, парк пуст, UDP-порт не открыт");
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::setupChart()
{
    auto *layout = new QVBoxLayout(ui->chartContainer);
    layout->setContentsMargins(0, 0, 0, 0);

    auto makeSeries = [](const QString &name, const QColor &color, qreal width, Qt::PenStyle style) {
        auto *series = new QLineSeries();
        series->setName(name);
        series->setPen(QPen(color, width, style));
        return series;
    };

    m_rawSeries = makeSeries("Высота сырая", QColor(140, 150, 175), 1.2, Qt::SolidLine);
    m_expSeries = makeSeries("Экспоненциальный (α=0.20)", kYellow, 2.5, Qt::SolidLine);
    m_kalmanSeries = makeSeries("Калман", kGreen, 2.0, Qt::SolidLine);
    m_compSeries = makeSeries("Комплементарный", kViolet, 1.6, Qt::DashLine);
    m_trueSeries = makeSeries("Истинная высота", QColor(255, 255, 255, 140), 1.0, Qt::DotLine);

    m_chart = new QChart();
    m_chart->setTheme(QChart::ChartThemeDark);
    m_chart->setBackgroundBrush(QColor(20, 27, 42));
    m_chart->setTitle("Высота: сырые и отфильтрованные данные");
    for (QLineSeries *series : {m_rawSeries, m_trueSeries, m_compSeries, m_kalmanSeries, m_expSeries}) {
        m_chart->addSeries(series);
    }
    m_chart->legend()->setVisible(true);
    m_chart->legend()->setAlignment(Qt::AlignTop);

    m_axisTime = new QValueAxis();
    m_axisTime->setTitleText("Время, с");
    m_axisTime->setLabelFormat("%.0f");
    m_axisTime->setRange(0, 30);
    m_axisAltitude = new QValueAxis();
    m_axisAltitude->setTitleText("Высота, м");
    m_axisAltitude->setLabelFormat("%.0f");
    m_axisAltitude->setRange(0, 50);
    m_chart->addAxis(m_axisTime, Qt::AlignBottom);
    m_chart->addAxis(m_axisAltitude, Qt::AlignLeft);
    for (QLineSeries *series : {m_rawSeries, m_trueSeries, m_compSeries, m_kalmanSeries, m_expSeries}) {
        series->attachAxis(m_axisTime);
        series->attachAxis(m_axisAltitude);
    }

    auto *chartView = new QChartView(m_chart, ui->chartContainer);
    chartView->setObjectName("chartView");
    chartView->setRenderHint(QPainter::Antialiasing);
    layout->addWidget(chartView);
}

void MainWindow::setupMap()
{
    m_scene = new QGraphicsScene(this);
    m_scene->setBackgroundBrush(QColor(12, 18, 32));
    ui->graphicsMap->setScene(m_scene);
    ui->graphicsMap->setRenderHint(QPainter::Antialiasing);
    ui->graphicsMap->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->graphicsMap->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    const QPoint center = MapProvider::latLonToTile(kMapCenterLat, kMapCenterLon, kZoom);
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            const QPoint number(center.x() + dx, center.y() + dy);
            auto *item = m_scene->addPixmap(QPixmap());
            item->setPos(number.x() * MapProvider::TILE_SIZE, number.y() * MapProvider::TILE_SIZE);
            item->setZValue(0);
            m_tileItems.append(item);
            m_tileNumbers.append(number);
        }
    }
    const QPoint first = m_tileNumbers.first();
    m_scene->setSceneRect(first.x() * MapProvider::TILE_SIZE, first.y() * MapProvider::TILE_SIZE,
                          3 * MapProvider::TILE_SIZE, 3 * MapProvider::TILE_SIZE);
    redrawTiles();
}

void MainWindow::setupEmulators()
{
    const QVector<QSpinBox *> spins = { ui->spinSysid1, ui->spinSysid2, ui->spinSysid3 };
    const QVector<QPushButton *> buttons = { ui->btnEmu1, ui->btnEmu2, ui->btnEmu3 };

    for (int i = 0; i < 3; ++i) {
        EmulatorRow row;
        row.simulator = new UavSimulator(static_cast<quint8>(spins[i]->value()),
                                         static_cast<quint16>(14551 + i), this);
        row.spinSysid = spins[i];
        row.button = buttons[i];
        m_emulators.append(row);
    }
}

void MainWindow::setupConnections()
{
    connect(m_mavlinkManager, &MavlinkManager::telemetryReceived,
            m_telemetryModel, &TelemetryModel::updateTelemetry);
    connect(m_mavlinkManager, &MavlinkManager::telemetryReceived,
            m_fleetRegistry, &FleetRegistry::onTelemetry);
    connect(m_fleetTimer, &QTimer::timeout, m_fleetRegistry, &FleetRegistry::checkTimeouts);

    connect(m_fleetRegistry, &FleetRegistry::vehicleAppeared, this, &MainWindow::onVehicleAppeared);
    connect(m_fleetRegistry, &FleetRegistry::vehicleUpdated, this, &MainWindow::onVehicleUpdated);
    connect(m_fleetRegistry, &FleetRegistry::vehicleLost, this, &MainWindow::onVehicleLost);

    connect(m_fleetRegistry, &FleetRegistry::vehicleUpdated, m_telemetryHub, &TelemetryHub::publish);
    connect(m_fleetRegistry, &FleetRegistry::vehicleUpdated, m_flightLogger, &FlightLogger::onTelemetry);
    connect(m_fleetRegistry, &FleetRegistry::vehicleLost, m_flightLogger, &FlightLogger::onVehicleLost);
    connect(m_telemetryHub, &TelemetryHub::broadcast, m_publisher, &TelemetryPublisher::publish);

    connect(m_telemetryModel, &TelemetryModel::altitudeSamples, this, &MainWindow::onAltitudeSamples);
    connect(m_telemetryModel, &TelemetryModel::filterQualityChanged, this, &MainWindow::onFilterQualityChanged);
    connect(m_telemetryModel, &TelemetryModel::telemetryChanged, this, &MainWindow::onTelemetryChanged);
    connect(m_telemetryModel, &TelemetryModel::filterChanged, this, &MainWindow::onFilterChanged);
    connect(m_telemetryModel, &TelemetryModel::flightModeChanged, this, &MainWindow::onFlightModeChanged);
    connect(m_telemetryModel, &TelemetryModel::flightModeChanged, m_flightLogger, &FlightLogger::onModeChanged);

    connect(m_mavlinkManager, &MavlinkManager::linkStateChanged, m_telemetryModel, &TelemetryModel::updateLink);
    connect(m_telemetryModel, &TelemetryModel::linkStateChanged, this, &MainWindow::onLinkStateChanged);
    connect(m_mavlinkManager, &MavlinkManager::linkLost, this, &MainWindow::onLinkLost);
    connect(m_mavlinkManager, &MavlinkManager::linkQualityChanged, this, &MainWindow::onLinkQualityChanged);
    connect(m_mavlinkManager, &MavlinkManager::packetReceived, this, &MainWindow::onPacketReceived);
    connect(m_mavlinkManager, &MavlinkManager::packetError, this, &MainWindow::onPacketError);
    connect(m_mavlinkManager, &MavlinkManager::packetError, m_flightLogger, [this](quint64, const QString &reason) {
        m_flightLogger->onWarning(0, "Пакет отброшен: " + reason);
    });
    connect(m_mavlinkManager, &MavlinkManager::uavStatusChanged, this, &MainWindow::onUavStatusChanged);
    connect(m_mavlinkManager, &MavlinkManager::uavStatusChanged, m_flightLogger,
            [this](quint8 sysid, bool healthy, const QString &status) {
                if (!healthy) {
                    m_flightLogger->onFault(sysid, "Отказ БПЛА: состояние " + status);
                }
            });
    connect(m_mavlinkManager, &MavlinkManager::commandSent, this, &MainWindow::onCommandSent);
    connect(m_mavlinkManager, &MavlinkManager::commandResult, this, &MainWindow::onCommandResult);
    connect(m_mavlinkManager, &MavlinkManager::commandResult, m_flightLogger,
            [this](int command, quint8 sysid, bool, const QString &message) {
                m_flightLogger->onCommand(command, QString("sysid=%1, %2").arg(int(sysid)).arg(message));
            });
    connect(m_mavlinkManager, &MavlinkManager::errorOccurred, this, &MainWindow::onMavlinkError);

    connect(m_publisher, &TelemetryPublisher::statusChanged, this, &MainWindow::onPublishStatusChanged);
    connect(m_publisher, &TelemetryPublisher::messageEcho, this, [this](const QString &topic, const QByteArray &payload) {
        onSubscriberMessage("MQTT", topic, payload);
    });
    connect(m_monitor, &TelemetrySubscriber::messageReceived, this, &MainWindow::onSubscriberMessage);
    connect(m_networkProvider, &NetworkTileProvider::tileReady, this, &MainWindow::redrawTiles);

    connect(ui->btnStartLink, &QPushButton::clicked, this, &MainWindow::onStartLinkClicked);
    connect(ui->btnStopLink, &QPushButton::clicked, this, &MainWindow::onStopLinkClicked);
    connect(ui->btnTakeoff, &QPushButton::clicked, this, &MainWindow::onTakeoffClicked);
    connect(ui->btnLand, &QPushButton::clicked, this, &MainWindow::onLandClicked);
    connect(ui->btnExportCsv, &QPushButton::clicked, this, &MainWindow::onExportCsvClicked);
    connect(ui->tableFleet, &QTableWidget::itemSelectionChanged, this, &MainWindow::onFleetSelectionChanged);
    connect(ui->comboMapProvider, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onMapProviderChanged);

    connect(ui->comboFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int index) {
        m_telemetryModel->setFilterType(static_cast<TelemetryModel::FilterType>(index));
    });
    connect(ui->spinAlpha, QOverload<double>::of(&QDoubleSpinBox::valueChanged),
            m_telemetryModel, &TelemetryModel::setAlpha);

    for (int i = 0; i < m_emulators.size(); ++i) {
        const EmulatorRow row = m_emulators[i];
        connect(row.button, &QPushButton::clicked, this, [this, row]() {
            if (row.simulator->isRunning()) {
                row.simulator->stop();
            } else {
                row.simulator->setSystemId(static_cast<quint8>(row.spinSysid->value()));
                row.simulator->start("127.0.0.1", kListenPort);
            }
        });
        connect(row.simulator, &UavSimulator::runningChanged, this, [this, row](bool running) {
            row.button->setText(running ? "Стоп" : "Старт");
            row.button->setProperty("running", running);
            row.button->style()->unpolish(row.button);
            row.button->style()->polish(row.button);
            row.spinSysid->setEnabled(!running);
            addLog(running ? "info" : "warning", row.simulator->systemId(),
                   running ? QString("Эмулятор запущен, порт %1").arg(int(row.simulator->localPort()))
                           : QString("Эмулятор остановлен"));
        });
    }

    ui->comboFilter->setCurrentIndex(TelemetryModel::Exponential);
}

void MainWindow::onStartLinkClicked()
{
    if (m_mavlinkManager->start(kListenPort)) {
        ui->btnStartLink->setEnabled(false);
        ui->btnStopLink->setEnabled(true);
        setPill(ui->labelLinkStatus, "Ожидание БПЛА…", "#8a6a1e");
        addLog("info", 0, QString("UDP-порт %1 открыт").arg(kListenPort));
    }
}

void MainWindow::onStopLinkClicked()
{
    m_mavlinkManager->stop();
    ui->btnStartLink->setEnabled(true);
    ui->btnStopLink->setEnabled(false);
    addLog("info", 0, "UDP-порт закрыт оператором");
}

void MainWindow::onTakeoffClicked()
{
    if (!m_telemetryModel->isLinkConnected()) {
        QMessageBox::warning(this, "Команда недоступна", "Невозможно отправить команду: нет связи с БПЛА.");
        return;
    }
    if (m_chartSysid == 0) {
        QMessageBox::information(this, "Аппарат не выбран", "Выберите аппарат в таблице парка.");
        return;
    }
    m_mavlinkManager->sendTakeoff(m_chartSysid, ui->spinTakeoffAltitude->value());
}

void MainWindow::onLandClicked()
{
    if (!m_telemetryModel->isLinkConnected()) {
        QMessageBox::warning(this, "Команда недоступна", "Невозможно отправить команду: нет связи с БПЛА.");
        return;
    }
    if (m_chartSysid == 0) {
        QMessageBox::information(this, "Аппарат не выбран", "Выберите аппарат в таблице парка.");
        return;
    }
    m_mavlinkManager->sendLand(m_chartSysid);
}

void MainWindow::onExportCsvClicked()
{
    const QString defaultPath = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)
                              + "/flight_log_" + QDateTime::currentDateTime().toString("yyyyMMdd_hhmmss") + ".csv";
    const QString path = QFileDialog::getSaveFileName(this, "Экспорт журнала", defaultPath, "CSV (*.csv)");
    if (path.isEmpty()) {
        return;
    }

    m_flightLogger->saveToFile(path);
    if (QFileInfo(path).exists() && QFileInfo(path).size() > 0) {
        addLog("info", 0, QString("Журнал сохранён: %1 (записей: %2)").arg(path).arg(m_flightLogger->recordCount()));
    } else {
        QMessageBox::warning(this, "Экспорт журнала", "Не удалось записать файл:\n" + path);
    }
}

void MainWindow::onFleetSelectionChanged()
{
    const QList<QTableWidgetItem *> selected = ui->tableFleet->selectedItems();
    if (selected.isEmpty()) {
        return;
    }
    const quint8 sysid = static_cast<quint8>(ui->tableFleet->item(selected.first()->row(), 0)->text().toInt());
    selectChartVehicle(sysid);
}

void MainWindow::onMapProviderChanged(int index)
{
    if (index < 0 || index >= m_providers.size()) {
        return;
    }
    m_mapProvider = m_providers[index];
    addLog("info", 0, "Картографический провайдер: " + m_mapProvider->name());
    redrawTiles();
}

void MainWindow::redrawTiles()
{
    for (int i = 0; i < m_tileItems.size(); ++i) {
        const QPoint number = m_tileNumbers[i];
        m_tileItems[i]->setPixmap(QPixmap::fromImage(m_mapProvider->tile(kZoom, number.x(), number.y())));
    }
    ui->labelCache->setText(QString("%1 · сетевых запросов: %2 · из кэша: %3")
                                .arg(m_mapProvider->name())
                                .arg(m_networkProvider->networkRequests())
                                .arg(m_networkProvider->cacheHits()));
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (m_scene) {
        ui->graphicsMap->fitInView(m_scene->sceneRect(), Qt::KeepAspectRatio);
    }
}

void MainWindow::onLinkStateChanged(bool connected, const QString &address, quint16 port)
{
    setCommandsEnabled(connected);
    if (connected) {
        setPill(ui->labelLinkStatus, "Связь установлена", "#1f9d61");
        addLog("info", 0, QString("Связь установлена (%1:%2)").arg(address).arg(port));
    } else if (!m_mavlinkManager->isListening()) {
        setPill(ui->labelLinkStatus, "Связь отсутствует", "#d83a4f");
        ui->labelSender->setText("—");
    }
}

void MainWindow::onLinkLost()
{
    setPill(ui->labelLinkStatus, "Связь потеряна", "#d83a4f");
    addLog("critical", 0, QString("Связь потеряна. Последний пакет: %1")
                              .arg(m_mavlinkManager->lastPacketTime().toString("hh:mm:ss")));
    if (!m_linkLossDialogShown) {
        m_linkLossDialogShown = true;
        QMessageBox::warning(this, "Связь потеряна", "Нет пакетов ни от одного аппарата более 3 секунд.");
    }
}

void MainWindow::onLinkQualityChanged(double packetsPerSecond, int quality)
{
    QColor color = kRed;
    if (quality == MavlinkManager::QualityGood) {
        color = kGreen;
    } else if (quality == MavlinkManager::QualityWeak) {
        color = kYellow;
    }
    ui->labelQuality->setText(QString("%1 пакет/с").arg(packetsPerSecond, 0, 'f', 1));
    ui->labelQuality->setStyleSheet(QString("color: %1; font-weight: bold;").arg(color.name()));
}

void MainWindow::onPacketReceived(quint64 received, quint64 lost)
{
    ui->labelPackets->setText(QString("Принято: %1 | Потеряно: %2").arg(received).arg(lost));
    ui->labelSender->setText(m_mavlinkManager->lastSender());
    if (lost > m_lastLostCount) {
        addLog("warning", 0, QString("Потеря пакетов: %1").arg(lost - m_lastLostCount));
        m_lastLostCount = lost;
    }
}

void MainWindow::onPacketError(quint64 errors, const QString &reason)
{
    ui->labelErrors->setText(QString::number(errors));
    addLog("warning", 0, "Пакет отброшен: " + reason);
}

void MainWindow::onAltitudeSamples(quint8 sysid, double raw, double exponential, double kalman,
                                   double complementary, double trueAltitude)
{
    if (m_chartSysid == 0) {
        selectChartVehicle(sysid);
    }
    if (sysid != m_chartSysid) {
        return;
    }

    const double t = chartTime();
    m_rawSeries->append(t, raw);
    m_expSeries->append(t, exponential);
    m_kalmanSeries->append(t, kalman);
    m_compSeries->append(t, complementary);
    m_trueSeries->append(t, trueAltitude);

    for (QLineSeries *series : {m_rawSeries, m_expSeries, m_kalmanSeries, m_compSeries, m_trueSeries}) {
        if (series->count() > 300) {
            series->remove(0);
        }
    }

    double low = trueAltitude;
    double high = trueAltitude;
    for (int i = 0; i < m_rawSeries->count(); ++i) {
        low = std::min(low, m_rawSeries->at(i).y());
        high = std::max(high, m_rawSeries->at(i).y());
    }
    m_axisTime->setRange(std::max(0.0, t - 30.0), std::max(30.0, t));
    m_axisAltitude->setRange(std::floor(low - 2.0), std::ceil(high + 2.0));
}

void MainWindow::onFilterQualityChanged(quint8 sysid, double rmsRaw, double rmsExponential,
                                        double rmsKalman, double rmsComplementary)
{
    if (sysid != m_chartSysid) {
        return;
    }
    ui->labelRmsRaw->setText(QString::number(rmsRaw, 'f', 3) + " м");
    ui->labelRmsExp->setText(QString::number(rmsExponential, 'f', 3) + " м");
    ui->labelRmsKalman->setText(QString::number(rmsKalman, 'f', 3) + " м");
    ui->labelRmsComp->setText(QString::number(rmsComplementary, 'f', 3) + " м");
}

void MainWindow::onTelemetryChanged(quint8 sysid, double, double, double altitude, double, const QString &)
{
    if (sysid == m_chartSysid) {
        ui->labelFilteredAltitude->setText(QString::number(altitude, 'f', 2) + " м");
    }
}

void MainWindow::onFilterChanged(int type, double alpha)
{
    m_expSeries->setName(QString("Экспоненциальный (α=%1)").arg(alpha, 0, 'f', 2));
    updateSeriesEmphasis();
    addLog("info", 0, QString("Фильтр: %1, α = %2").arg(ui->comboFilter->itemText(type)).arg(alpha, 0, 'f', 2));
}

void MainWindow::onFlightModeChanged(quint8 sysid, const QString &mode)
{
    addLog("info", sysid, "Режим полёта: " + mode);
}

void MainWindow::onVehicleAppeared(quint8 sysid)
{
    if (!m_rows.contains(sysid)) {
        const int row = ui->tableFleet->rowCount();
        ui->tableFleet->insertRow(row);
        for (int column = 0; column < 6; ++column) {
            auto *item = new QTableWidgetItem();
            item->setTextAlignment(Qt::AlignCenter);
            ui->tableFleet->setItem(row, column, item);
        }
        ui->tableFleet->item(row, 0)->setText(QString::number(int(sysid)));
        ui->tableFleet->item(row, 0)->setForeground(vehicleColor(sysid));
        m_rows.insert(sysid, row);
    }
    QTableWidgetItem *status = ui->tableFleet->item(m_rows.value(sysid), 5);
    status->setText("Online");
    status->setForeground(kGreen);

    if (!m_markers.contains(sysid)) {
        auto *marker = m_scene->addEllipse(-9, -9, 18, 18, QPen(Qt::white, 2), QBrush(vehicleColor(sysid)));
        marker->setZValue(10);
        auto *label = m_scene->addSimpleText(QString::number(int(sysid)));
        label->setBrush(Qt::white);
        label->setZValue(11);
        m_markers.insert(sysid, marker);
        m_markerLabels.insert(sysid, label);
    }
    m_markers.value(sysid)->setBrush(vehicleColor(sysid));
    m_markerLabels.value(sysid)->setText(QString("sysid %1").arg(int(sysid)));

    addLog("info", sysid, "Аппарат появился в парке");
}

void MainWindow::onVehicleUpdated(quint8 sysid, double lat, double lon, double alt)
{
    const int row = m_rows.value(sysid, -1);
    if (row >= 0) {
        ui->tableFleet->item(row, 1)->setText(QTime::currentTime().toString("hh:mm:ss.zzz"));
        ui->tableFleet->item(row, 2)->setText(QString::number(lat, 'f', 7));
        ui->tableFleet->item(row, 3)->setText(QString::number(lon, 'f', 7));
        ui->tableFleet->item(row, 4)->setText(QString::number(alt, 'f', 1) + " м");
    }

    const QPointF position = MapProvider::latLonToPixel(lat, lon, kZoom);
    if (QGraphicsEllipseItem *marker = m_markers.value(sysid, nullptr)) {
        marker->setPos(position);
        m_markerLabels.value(sysid)->setPos(position + QPointF(12, -22));
    }

    if (sysid == m_chartSysid) {
        const QPoint tile = MapProvider::latLonToTile(lat, lon, kZoom);
        ui->labelTile->setText(QString("sysid %1 → тайл z%2: x = %3, y = %4")
                                   .arg(int(sysid)).arg(kZoom).arg(tile.x()).arg(tile.y()));
    }
}

void MainWindow::onVehicleLost(quint8 sysid)
{
    const int row = m_rows.value(sysid, -1);
    if (row >= 0) {
        QTableWidgetItem *status = ui->tableFleet->item(row, 5);
        status->setText("Offline");
        status->setForeground(kRed);
    }
    if (QGraphicsEllipseItem *marker = m_markers.value(sysid, nullptr)) {
        marker->setBrush(QColor(120, 120, 130));
        m_markerLabels.value(sysid)->setText(QString("sysid %1 (offline)").arg(int(sysid)));
    }
    addLog("critical", sysid, "Связь с аппаратом потеряна: нет пакетов более 3 с");
}

void MainWindow::onUavStatusChanged(quint8 sysid, bool healthy, const QString &status)
{
    addLog(healthy ? "info" : "critical", sysid, "Состояние БПЛА: " + status);
}

void MainWindow::onCommandSent(int command, quint8 sysid, double parameter)
{
    QString text = MavlinkMessageParser::commandName(command);
    if (command == Mavlink::CMD_NAV_TAKEOFF) {
        text += QString(", высота %1 м").arg(parameter, 0, 'f', 0);
    }
    setPill(ui->labelCommandStatus, QString("sysid %1: ожидание COMMAND_ACK…").arg(int(sysid)), "#8a6a1e");
    addLog("info", sysid, "Отправлена " + text);
}

void MainWindow::onCommandResult(int command, quint8 sysid, bool accepted, const QString &message)
{
    setPill(ui->labelCommandStatus, QString("sysid %1: %2").arg(int(sysid)).arg(message),
            accepted ? "#1f9d61" : "#d83a4f");
    addLog(accepted ? "info" : "warning", sysid,
           QString("%1: %2").arg(MavlinkMessageParser::commandName(command)).arg(message));
}

void MainWindow::onMavlinkError(const QString &message)
{
    addLog("warning", 0, message);
    statusBar()->showMessage("Ошибка: " + message, 5000);
}

void MainWindow::onPublishStatusChanged(const QString &status, bool mqtt)
{
    ui->labelPublishStatus->setText(status);
    ui->labelPublishStatus->setStyleSheet(mqtt ? "color: #3ee089;" : "color: #ffc448;");
    addLog("info", 0, status);
}

void MainWindow::onSubscriberMessage(const QString &source, const QString &topic, const QByteArray &payload)
{
    const int count = ++m_subscriberCounts[topic];
    const QString text = QString("[%1] %2  №%3  %4").arg(source, topic).arg(count).arg(QString::fromUtf8(payload));

    for (int i = 0; i < ui->listSubscriber->count(); ++i) {
        QListWidgetItem *item = ui->listSubscriber->item(i);
        if (item->data(Qt::UserRole).toString() == topic) {
            item->setText(text);
            return;
        }
    }
    auto *item = new QListWidgetItem(text);
    item->setData(Qt::UserRole, topic);
    ui->listSubscriber->addItem(item);
}

void MainWindow::selectChartVehicle(quint8 sysid)
{
    if (sysid == m_chartSysid) {
        return;
    }
    m_chartSysid = sysid;
    for (QLineSeries *series : {m_rawSeries, m_expSeries, m_kalmanSeries, m_compSeries, m_trueSeries}) {
        series->clear();
    }
    ui->labelChartUav->setText(QString("sysid %1").arg(int(sysid)));
    ui->labelChartUav->setStyleSheet(QString("color: %1; font-weight: bold;").arg(vehicleColor(sysid).name()));
}

void MainWindow::updateSeriesEmphasis()
{
    const int type = m_telemetryModel->filterType();
    auto setWidth = [](QLineSeries *series, qreal width) {
        QPen pen = series->pen();
        pen.setWidthF(width);
        series->setPen(pen);
    };
    setWidth(m_rawSeries, type == TelemetryModel::NoFilter ? 3.0 : 1.2);
    setWidth(m_expSeries, type == TelemetryModel::Exponential ? 3.5 : 1.5);
    setWidth(m_kalmanSeries, type == TelemetryModel::Kalman ? 3.5 : 1.5);
}

void MainWindow::addLog(const QString &severity, quint8 sysid, const QString &text)
{
    QColor color = kGray;
    if (severity == "warning") {
        color = kYellow;
    } else if (severity == "critical") {
        color = kRed;
    }

    const QString line = QString("[%1] %2 sysid=%3  %4")
                             .arg(QTime::currentTime().toString("hh:mm:ss"))
                             .arg(severity.toUpper(), -8)
                             .arg(int(sysid))
                             .arg(text);
    auto *item = new QListWidgetItem(line);
    item->setForeground(color);
    ui->listLog->addItem(item);
    while (ui->listLog->count() > 200) {
        delete ui->listLog->takeItem(0);
    }
    ui->listLog->scrollToBottom();
}

void MainWindow::setPill(QLabel *label, const QString &text, const QString &color)
{
    label->setText(text);
    label->setStyleSheet(QString("background: %1; color: white; font-weight: bold; "
                                 "border-radius: 10px; padding: 5px 14px;").arg(color));
}

void MainWindow::setCommandsEnabled(bool enabled)
{
    ui->btnTakeoff->setEnabled(enabled);
    ui->btnLand->setEnabled(enabled);
}

QColor MainWindow::vehicleColor(quint8 sysid) const
{
    static const QVector<QColor> palette = { kBlue, kYellow, kViolet, kGreen, QColor(255, 140, 90) };
    return palette[(sysid - 1) % palette.size()];
}

double MainWindow::chartTime() const
{
    return m_clock.elapsed() / 1000.0;
}
