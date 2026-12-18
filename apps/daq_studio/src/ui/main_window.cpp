#include "ui/main_window.h"

#include <algorithm>
#include <map>
#include <QActionGroup>
#include <QApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QUrl>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFormLayout>
#include <QLineEdit>
#include <QTabBar>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QShortcut>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <exception>

#include "core/acquisition_engine.h"
#include "core/alarm_monitor.h"
#include "core/channel_registry.h"
#include "core/math_engine.h"
#include "core/recorder.h"
#include "core/daq_session.h"
#include "ui/add_device_dialog.h"
#include "ui/app_options.h"
#include "ui/alarm_panel.h"
#include "ui/channel_table_widget.h"
#include "ui/logo_strip.h"
#include "ui/math_dialog.h"
#include "ui/playback_page.h"
#include "ui/yt_plot_widget.h"
#include "ui/recording_panel.h"
#include "ui/sequence_panel.h"
#include "ui/user_dialogs.h"
#include "core/report_writer.h"
#include "core/user_store.h"
#include "ui/dashboard_page.h"
#include "ui/learn_controller.h"
#include "ui/learn_panel.h"
#include "ui/panels.h"
#include "ui/property_panel.h"
#include "ui/theme.h"

namespace daq_studio
{

namespace
{

enum ItemRole
{
    KindRole = Qt::UserRole + 1,  // "device" / "channel" / "signal"
    GlobalIdRole,
    PropertiesRole                // QVariantList of {name, value} pairs
};

// Changes when the docks change, so that an old saved layout is not applied.
constexpr int kLayoutVersion = 2;

QVariantList pairs(std::initializer_list<std::pair<QString, QString>> list)
{
    QVariantList result;
    for (const auto& p : list)
        result.push_back(QStringList{p.first, p.second});
    return result;
}

QString rateText(double hz)
{
    return hz >= 1000 ? QStringLiteral("%1 kS/s").arg(hz / 1000, 0, 'f', 1) : QStringLiteral("%1 S/s").arg(hz, 0, 'f', 0);
}

}  // namespace

MainWindow::MainWindow(const QString& modulePath, QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("openDAQ Studio %1").arg(QApplication::applicationVersion()));
    resize(1440, 900);
    setDockOptions(AnimatedDocks | AllowTabbedDocks | AllowNestedDocks);

    registry_ = std::make_unique<ChannelRegistry>();
    engine_ = std::make_unique<AcquisitionEngine>();
    recorder_ = std::make_unique<Recorder>();
    math_ = std::make_unique<MathEngine>(*registry_, *engine_);
    engine_->addSink(math_.get());
    engine_->addSink(recorder_.get());
    alarms_ = std::make_unique<AlarmMonitor>(*registry_);
    engine_->addSink(alarms_.get());
    connect(alarms_.get(), &AlarmMonitor::alarmChanged, this,
            [this](const AlarmEvent& e)
            {
                log(e.cleared ? tr("警報解除：%1 已回到限值內（最差 %2 %3）").arg(e.channel).arg(e.value).arg(e.unit)
                              : tr("警報：%1 %2 限值 %3 %4（目前 %5 %4）").arg(e.channel, e.high ? tr("超過上限") : tr("低於下限")).arg(e.limit).arg(e.unit).arg(e.value));
            });
    learnController_ = new LearnController(this);
    const QSettings settings;
    registry_->loadSettings(settings.value(QStringLiteral("channels")).toByteArray());

    tabs_ = new QTabWidget(this);
    tabs_->setDocumentMode(true);
    tabs_->setTabBarAutoHide(true);
    tabs_->setTabsClosable(true);
    connect(tabs_, &QTabWidget::tabCloseRequested, this,
            [this](int index)
            {
                if (index > 0)
                    delete tabs_->widget(index);
            });

    createDocks();
    createActions();
    createStatusBar();

    log(tr("openDAQ SDK %1，模組路徑：%2").arg(DaqSession::sdkVersion(), modulePath));
    try
    {
        session_ = std::make_unique<DaqSession>(modulePath);
        for (const auto& line : session_->moduleDiagnostics())
            log(line);
        log(tr("openDAQ instance 已建立。"));
    }
    catch (const std::exception& e)
    {
        log(tr("錯誤：無法建立 openDAQ instance：%1").arg(QString::fromLocal8Bit(e.what())));
        QMessageBox::critical(this, tr("openDAQ 初始化失敗"), QString::fromLocal8Bit(e.what()));
    }
    properties_->setSession(session_.get());

    pages_ = new QStackedWidget(this);
    welcome_ = createWelcomePage();
    pages_->addWidget(welcome_);
    pages_->addWidget(tabs_);
    setCentralWidget(pages_);

    auto* live = createDashboardPage();
    live->setColumns(1);
    live->addPanel(QStringLiteral("yt"));
    live->addPanel(QStringLiteral("numeric"));
    tabs_->addTab(live, tr("即時"));
    tabs_->tabBar()->setTabButton(0, QTabBar::RightSide, nullptr);
    tabs_->tabBar()->setTabButton(0, QTabBar::LeftSide, nullptr);

    connect(registry_.get(), &ChannelRegistry::channelsChanged, this, &MainWindow::restartIfRunning);
    connect(engine_.get(), &AcquisitionEngine::errorOccurred, this, [this](const QString& m) { log(tr("擷取錯誤：%1").arg(m)); });
    connect(engine_.get(), &AcquisitionEngine::stopped, this, &MainWindow::updateStatus);
    connect(engine_.get(), &AcquisitionEngine::started, this, &MainWindow::updateStatus);

    // Channel settings are stored shortly after the last change
    saveTimer_ = new QTimer(this);
    saveTimer_->setSingleShot(true);
    saveTimer_->setInterval(1000);
    connect(saveTimer_, &QTimer::timeout, this, &MainWindow::saveSettings);
    connect(registry_.get(), &ChannelRegistry::channelsChanged, saveTimer_, qOverload<>(&QTimer::start));
    connect(registry_.get(), &ChannelRegistry::settingsChanged, saveTimer_, qOverload<>(&QTimer::start));

    registerHelp();
    attachPanelHelp(live);
    connect(&Theme::instance(), &Theme::changed, this, &MainWindow::updateIcons);
    updateIcons();

    restoreGeometry(settings.value(QStringLiteral("geometry")).toByteArray());
    restoreState(settings.value(QStringLiteral("windowState")).toByteArray(), kLayoutVersion);

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &MainWindow::tick);
    timer_->start(50);
    updateStatus();
}

MainWindow::~MainWindow()
{
    // The panels use the registry, engine and session, which are destroyed before the child widgets
    timer_->stop();
    engine_->disconnect(this);
    registry_->disconnect();
    engine_->stop();
    delete takeCentralWidget();
    for (auto* dock : {recordDock_, alarmDock_, sequenceDock_})
        delete dock;
    delete channelDock_;
    delete propertyDock_;
    delete learnDock_;
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    saveSettings();
    QSettings settings;
    settings.setValue(QStringLiteral("geometry"), saveGeometry());
    settings.setValue(QStringLiteral("windowState"), saveState(kLayoutVersion));
    QMainWindow::closeEvent(event);
}

void MainWindow::saveSettings()
{
    QSettings().setValue(QStringLiteral("channels"), registry_->saveSettings());
}

void MainWindow::tick()
{
    if (alarms_ && alarmLabel_)
    {
        const int active = alarms_->activeCount();
        alarmLabel_->setText(active > 0 ? tr("<span style='color:#d62728'>● 警報 %1：%2</span>").arg(active).arg(alarms_->activeChannels().join(QStringLiteral("、")).toHtmlEscaped()) : QString());
    }
    if (auto* page = qobject_cast<DashboardPage*>(tabs_->currentWidget()); page && pages_->currentWidget() == tabs_)
        page->refresh();
    checkConnection();
    if (engine_->running() && (!sinceStatus_.isValid() || sinceStatus_.elapsed() > 500))
    {
        updateStatus();
        reportGaps();
        sinceStatus_.start();
    }
}

namespace
{
constexpr qint64 kStallMs = 5000;     // no samples for this long = connection lost
constexpr qint64 kRetryMs = 4000;     // pause between two reconnect attempts
}  // namespace

void MainWindow::checkConnection()
{
    if (!session_)
        return;

    if (lostConnections_.isEmpty())
    {
        if (!engine_->running() || engine_->msSinceLastData() < kStallMs)
            return;
        // Only devices on the network can drop off; simulated devices never stall.
        const auto devices = session_->devices();
        QVector<DeviceSnapshot> lost;
        for (const auto& d : devices)
            if (DaqSession::isLtConnection(d.connectionString))
                lost.push_back(d);
        if (lost.isEmpty())
            return;

        resumeAfterReconnect_ = true;
        engine_->stop();
        for (const auto& d : lost)
        {
            lostConnections_ << d.connectionString;
            session_->removeDevice(d.globalId);
        }
        reconnectAttempts_ = 0;
        reachableFailureLogged_ = false;
        sinceReconnectTry_.invalidate();
        log(tr("與裝置的連線中斷（%1 秒沒有收到資料）：%2。程式會自動重新連線，連上後繼續擷取。")
                .arg(kStallMs / 1000)
                .arg(lostConnections_.join(QStringLiteral("、"))));
        refreshTree();
        return;
    }

    // Do not hammer a device that is not ready: 4 s at first, later 8 s and 15 s
    const qint64 retryMs = reconnectAttempts_ < 5 ? kRetryMs : (reconnectAttempts_ < 10 ? 2 * kRetryMs : 15000);
    if (sinceReconnectTry_.isValid() && sinceReconnectTry_.elapsed() < retryMs)
        return;
    sinceReconnectTry_.start();
    tryReconnect();
}

void MainWindow::tryReconnect()
{
    ++reconnectAttempts_;
    QStringList stillLost;
    bool added = false;
    for (const auto& connection : lostConnections_)
    {
        if (!DaqSession::isReachable(connection))
        {
            stillLost << connection;
            continue;
        }
        try
        {
            session_->addDevice(connection);
            added = true;
            log(tr("已重新連線：%1").arg(connection));
        }
        catch (const std::exception& e)
        {
            stillLost << connection;
            // the device may need a few seconds to be ready again: log only the first failure
            // The network is back (the port answers) but the device gives no signals: it probably still holds the
            // old connection. Say it once; cabling problems (port closed) are not logged on every attempt.
            if (!reachableFailureLogged_)
            {
                reachableFailureLogged_ = true;
                log(tr("裝置已有回應，但還不能使用：%1（%2）。裝置可能還佔用舊的連線，會繼續嘗試；"
                       "若一直不行，請重新啟動裝置（例如 BMX60 重新上電）。")
                        .arg(connection, QString::fromLocal8Bit(e.what())));
            }
        }
    }
    if (!stillLost.isEmpty() && reconnectAttempts_ % 15 == 0)
        log(tr("仍在嘗試重新連線（第 %1 次）：%2。要放棄的話，請按「移除」。").arg(reconnectAttempts_).arg(stillLost.join(QStringLiteral("、"))));
    lostConnections_ = stillLost;
    if (added)
        refreshTree();
    if (lostConnections_.isEmpty() && resumeAfterReconnect_)
    {
        resumeAfterReconnect_ = false;
        toggleAcquisition();
    }
    updateStatus();
}

void MainWindow::reportGaps()
{
    quint64 gaps = 0, lost = 0;
    for (const auto& c : registry_->channels())
    {
        gaps += c->gapCount;
        lost += c->lostSamples;
    }
    // At most one line every ten seconds, a bad connection would fill the log otherwise
    if (gaps <= loggedGaps_ || (sinceGapLog_.isValid() && sinceGapLog_.elapsed() < 10000))
        return;
    log(tr("資料有缺漏：目前共 %1 次、%2 筆（所有通道合計）。波形圖上的橘色標記就是缺漏的位置。").arg(gaps).arg(lost));
    loggedGaps_ = gaps;
    sinceGapLog_.start();
}

void MainWindow::toggleAcquisition()
{
    if (engine_->running())
    {
        engine_->stop();
        log(tr("已停止擷取。"));
        updateStatus();
        return;
    }
    const auto channels = registry_->deviceChannels();
    if (channels.empty())
    {
        log(tr("沒有可擷取的通道：請先連線裝置，並在下方通道表勾選要顯示的通道。"));
        return;
    }
    loggedGaps_ = 0;
    sinceGapLog_.invalidate();
    math_->reset();
    alarms_->reset();
    const QString error = engine_->start(channels);
    if (!error.isEmpty())
        log(tr("無法開始擷取：%1").arg(error));
    else
        log(tr("開始擷取 %1 個通道。").arg(channels.size()));
}

void MainWindow::startAcquisition()
{
    if (!engine_->running())
        toggleAcquisition();
}

void MainWindow::restartIfRunning()
{
    if (!engine_->running() || restartPending_)
        return;
    restartPending_ = true;
    QTimer::singleShot(0, this, [this]() {
        restartPending_ = false;
        if (!engine_->running())
            return;
        engine_->stop();
        const auto channels = registry_->deviceChannels();
        if (!channels.empty())
        {
            math_->reset();
            alarms_->reset();
            engine_->start(channels);
        }
    });
}

DashboardPage* MainWindow::createDashboardPage()
{
    AppContext ctx{registry_.get(), engine_.get(), session_.get()};
    auto* page = new DashboardPage(ctx, tabs_);
    connect(page, &DashboardPage::explainRequested, this,
            [this](DashboardPanel* panel)
            {
                const auto channels = panel->channels();
                explain(panel->learnTopic(), channels.empty() ? LearnValues() : valuesForChannel(channels.front()->id));
            });
    return page;
}

void MainWindow::addDashboardTab()
{
    auto* page = createDashboardPage();
    page->setColumns(2);
    page->addPanel(QStringLiteral("yt"));
    attachPanelHelp(page);
    const int index = tabs_->addTab(page, tr("儀表板 %1").arg(tabs_->count()));
    tabs_->setCurrentIndex(index);
    pages_->setCurrentWidget(tabs_);
}

QString MainWindow::saveProjectFile(const QString& path)
{
    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("daq-studio-project");
    root[QStringLiteral("version")] = 1;
    QJsonArray devices;
    if (session_)
        for (const auto& d : session_->devices())
            devices.push_back(d.connectionString);
    root[QStringLiteral("devices")] = devices;
    root[QStringLiteral("channels")] = QString::fromUtf8(registry_->saveSettings());
    root[QStringLiteral("math")] = registry_->mathChannelsToJson();
    QJsonArray dashboards;
    for (int i = 0; i < tabs_->count(); ++i)
    {
        if (auto* page = qobject_cast<DashboardPage*>(tabs_->widget(i)))
        {
            QJsonObject o;
            o[QStringLiteral("title")] = tabs_->tabText(i);
            o[QStringLiteral("page")] = page->save();
            dashboards.push_back(o);
        }
    }
    root[QStringLiteral("dashboards")] = dashboards;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly))
        return tr("無法寫入檔案：%1").arg(path);
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return {};
}

QString MainWindow::loadProjectFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return tr("無法開啟檔案：%1").arg(path);
    QJsonParseError parseError;
    const auto doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (doc.isNull() || doc.object()[QStringLiteral("format")].toString() != QLatin1String("daq-studio-project"))
        return tr("這不是 openDAQ Studio 專案檔");
    const auto root = doc.object();
    if (!session_)
        return tr("openDAQ 尚未初始化");

    if (engine_->running())
        engine_->stop();

    lostConnections_.clear();
    resumeAfterReconnect_ = false;

    // devices first, so the channels exist when their settings and the dashboards are applied
    QStringList connected;
    for (const auto& d : session_->devices())
        connected << d.connectionString;
    QStringList failed;
    for (const auto& value : root[QStringLiteral("devices")].toArray())
    {
        const QString connection = value.toString();
        if (connected.contains(connection))
            continue;
        try
        {
            log(tr("連線中：%1").arg(connection));
            session_->addDevice(connection);
        }
        catch (const std::exception& e)
        {
            failed << connection;
            log(tr("專案中的裝置無法連線：%1（%2）").arg(connection, QString::fromLocal8Bit(e.what())));
        }
    }
    refreshTree();

    registry_->removeMathChannels();
    registry_->loadSettings(root[QStringLiteral("channels")].toString().toUtf8());
    registry_->mathChannelsFromJson(root[QStringLiteral("math")].toArray());

    // dashboards: reuse the first tab, drop the other dashboards (playback tabs stay)
    for (int i = tabs_->count() - 1; i > 0; --i)
        if (qobject_cast<DashboardPage*>(tabs_->widget(i)))
            delete tabs_->widget(i);
    bool first = true;
    for (const auto& value : root[QStringLiteral("dashboards")].toArray())
    {
        const auto o = value.toObject();
        DashboardPage* page = nullptr;
        if (first)
        {
            page = qobject_cast<DashboardPage*>(tabs_->widget(0));
            tabs_->setTabText(0, o[QStringLiteral("title")].toString(tr("即時")));
        }
        else
        {
            page = createDashboardPage();
            tabs_->addTab(page, o[QStringLiteral("title")].toString(tr("儀表板")));
        }
        first = false;
        if (page)
        {
            page->load(o[QStringLiteral("page")].toObject());
            attachPanelHelp(page);
        }
    }
    tabs_->setCurrentIndex(0);
    log(tr("已開啟專案：%1").arg(path));
    if (!failed.isEmpty())
        return tr("專案已載入，但這些裝置無法連線：%1").arg(failed.join(QStringLiteral("、")));
    return {};
}

void MainWindow::saveProject()
{
    const QString path = QFileDialog::getSaveFileName(this, tr("儲存專案"), QStringLiteral("project.daqproj"), tr("openDAQ Studio 專案 (*.daqproj)"));
    if (path.isEmpty())
        return;
    const QString error = saveProjectFile(path);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("無法儲存"), error);
    else
        log(tr("專案已儲存：%1").arg(path));
}

void MainWindow::openProject()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("開啟專案"), QString(), tr("openDAQ Studio 專案 (*.daqproj)"));
    if (path.isEmpty())
        return;
    const QString error = loadProjectFile(path);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("開啟專案"), error);
}

void MainWindow::openRecording()
{
    const QString path = QFileDialog::getOpenFileName(this, tr("開啟錄製檔"), recordingPanel_->folder(), tr("錄製檔 (*.csv *.tdms *.h5 *.hdf5)"));
    if (path.isEmpty())
        return;
    const QString error = openRecordingFile(path);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("無法開啟"), error);
}

QString MainWindow::openRecordingFile(const QString& path)
{
    auto* page = new PlaybackPage(tabs_);
    const QString error = page->load(path);
    if (!error.isEmpty())
    {
        delete page;
        log(tr("無法開啟錄製檔：%1").arg(error));
        return error;
    }
    learnController_->attach(page, QStringLiteral("playback"));
    const int index = tabs_->addTab(page, page->title());
    tabs_->setTabToolTip(index, path);
    tabs_->setCurrentIndex(index);
    pages_->setCurrentWidget(tabs_);
    log(tr("已開啟錄製檔：%1").arg(path));
    return {};
}

void MainWindow::addMathChannel()
{
    if (registry_->channels().empty())
    {
        log(tr("請先連線裝置，才能建立數學通道。"));
        return;
    }
    MathDialog dialog(*registry_, this);
    if (dialog.exec() == QDialog::Accepted)
        log(tr("已新增數學通道，可在通道表勾選顯示、在面板選用，也能一起錄製。"));
}

void MainWindow::addPanelToCurrentPage(const QString& typeId)
{
    if (auto* page = qobject_cast<DashboardPage*>(tabs_->currentWidget()))
    {
        page->addPanel(typeId);
        attachPanelHelp(page);
    }
}

// ------------------------------------------------------------- window parts

void MainWindow::createDocks()
{
    const auto addDock = [this](const QString& title, const char* name, QWidget* widget, Qt::DockWidgetArea area)
    {
        auto* dock = new QDockWidget(title, this);
        dock->setObjectName(QString::fromLatin1(name));
        dock->setWidget(widget);
        addDockWidget(area, dock);
        return dock;
    };

    tree_ = new QTreeWidget(this);
    tree_->setHeaderLabels({tr("名稱"), tr("資訊")});
    tree_->setMinimumWidth(200);
    tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::showSelectedProperties);
    deviceDock_ = addDock(tr("裝置與通道"), "deviceDock", tree_, Qt::LeftDockWidgetArea);

    properties_ = new PropertyPanel(this);
    connect(properties_, &PropertyPanel::message, this, &MainWindow::log);
    propertyDock_ = addDock(tr("屬性"), "propDock", properties_, Qt::LeftDockWidgetArea);

    channelTable_ = new ChannelTableWidget(*registry_, this);
    channelDock_ = addDock(tr("通道表"), "channelDock", channelTable_, Qt::BottomDockWidgetArea);
    log_ = new QPlainTextEdit(this);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(5000);
    logDock_ = addDock(tr("訊息紀錄"), "logDock", log_, Qt::BottomDockWidgetArea);
    tabifyDockWidget(channelDock_, logDock_);
    recordingPanel_ = new RecordingPanel(*registry_, *engine_, *recorder_, this);
    recordingPanel_->setStartAcquisition([this] { startAcquisition(); });
    connect(recordingPanel_, &RecordingPanel::message, this, &MainWindow::log);
    recordDock_ = addDock(tr("錄製"), "recordDock", recordingPanel_, Qt::BottomDockWidgetArea);
    alarmPanel_ = new AlarmPanel(*alarms_, this);
    alarmDock_ = addDock(tr("警報"), "alarmDock", alarmPanel_, Qt::BottomDockWidgetArea);
    tabifyDockWidget(channelDock_, recordDock_);
    tabifyDockWidget(recordDock_, alarmDock_);
    sequencePanel_ = new SequencePanel(*registry_, this);
    sequencePanel_->runner().setRecordHooks([this] { return recordingPanel_->startNow(); }, [this] { recordingPanel_->stopNow(); });
    connect(sequencePanel_, &SequencePanel::message, this, &MainWindow::log);
    sequenceDock_ = addDock(tr("測試程序"), "sequenceDock", sequencePanel_, Qt::BottomDockWidgetArea);
    tabifyDockWidget(alarmDock_, sequenceDock_);
    channelDock_->raise();

    learnPanel_ = new LearnPanel(this);
    learnPanel_->setConnections(
        [this]
        {
            QStringList connections;
            if (session_)
                for (const auto& device : session_->devices())
                    connections << device.connectionString;
            return connections;
        });
    learnDock_ = addDock(tr("程式說明"), "learnDock", learnPanel_, Qt::RightDockWidgetArea);
    learnDock_->hide();

    // The side docks reach down to the status bar; the center keeps its full width above the table
    setCorner(Qt::BottomLeftCorner, Qt::LeftDockWidgetArea);
    setCorner(Qt::BottomRightCorner, Qt::RightDockWidgetArea);
    resizeDocks({deviceDock_, learnDock_}, {310, 470}, Qt::Horizontal);
    resizeDocks({deviceDock_, propertyDock_}, {360, 440}, Qt::Vertical);
    resizeDocks({channelDock_}, {230}, Qt::Vertical);
}

void MainWindow::createActions()
{
    auto* fileMenu = menuBar()->addMenu(tr("檔案(&F)"));
    openProjectAction_ = fileMenu->addAction(tr("開啟專案(&P)…"), this, &MainWindow::openProject);
    auto* saveProjectAction = fileMenu->addAction(tr("儲存專案(&S)…"), this, &MainWindow::saveProject);
    saveProjectAction->setShortcut(QKeySequence::Save);
    fileMenu->addSeparator();
    auto* openAction = fileMenu->addAction(tr("開啟錄製檔(&O)…"), this, &MainWindow::openRecording);
    openAction->setShortcut(QKeySequence::Open);
    fileMenu->addAction(tr("產生 PDF 報表(&R)…"), this, &MainWindow::exportReport);
    fileMenu->addSeparator();
    usersAction_ = fileMenu->addAction(tr("使用者管理…"), this, &MainWindow::manageUsers);
    switchUserAction_ = fileMenu->addAction(tr("切換使用者…"), this, &MainWindow::switchUser);
    fileMenu->addSeparator();
    auto* quitAction = fileMenu->addAction(tr("結束(&X)"), this, &QWidget::close);
    quitAction->setShortcut(QKeySequence::Quit);

    auto* analysisMenu = menuBar()->addMenu(tr("分析(&N)"));
    mathAction_ = analysisMenu->addAction(tr("新增數學通道(&M)…"), this, &MainWindow::addMathChannel);

    auto* deviceMenu = menuBar()->addMenu(tr("裝置(&D)"));
    addAction_ = deviceMenu->addAction(tr("新增裝置(&A)…"), this, &MainWindow::addDevice);
    addAction_->setIconText(tr("新增裝置"));
    addAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    simulateAction_ = deviceMenu->addAction(tr("加入模擬裝置(&S)"), this, &MainWindow::addSimulatedDevice);
    simulateAction_->setIconText(tr("模擬裝置"));
    deviceMenu->addSeparator();
    removeAction_ = deviceMenu->addAction(tr("移除選取的裝置(&R)"), this, &MainWindow::removeSelectedDevice);
    removeAction_->setIconText(tr("移除"));
    removeAllAction_ = deviceMenu->addAction(tr("移除全部裝置"), this, &MainWindow::removeAllDevices);
    deviceMenu->addSeparator();
    refreshAction_ = deviceMenu->addAction(tr("重新整理(&F)"), this, &MainWindow::refreshTree);
    refreshAction_->setIconText(tr("重新整理"));
    refreshAction_->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_R));

    auto* acqMenu = menuBar()->addMenu(tr("擷取(&A)"));
    startAction_ = acqMenu->addAction(tr("開始擷取"), this, &MainWindow::toggleAcquisition);
    startAction_->setShortcut(QKeySequence(Qt::Key_F5));
    stopAction_ = acqMenu->addAction(tr("停止"), this, &MainWindow::toggleAcquisition);
    stopAction_->setShortcut(QKeySequence(Qt::Key_F6));

    auto* viewMenu = menuBar()->addMenu(tr("檢視(&V)"));
    viewMenu->addAction(tr("新增儀表板分頁"), this, &MainWindow::addDashboardTab);
    auto* addPanelMenu = viewMenu->addMenu(tr("新增顯示面板"));
    for (const auto& t : panelTypes())
    {
        const QString id = t.first;
        addPanelMenu->addAction(t.second, this, [this, id]() { addPanelToCurrentPage(id); });
    }
    auto* columnsMenu = viewMenu->addMenu(tr("面板排成幾欄"));
    for (int columns = 1; columns <= 3; ++columns)
        columnsMenu->addAction(tr("%1 欄").arg(columns), this,
                               [this, columns]
                               {
                                   if (auto* page = qobject_cast<DashboardPage*>(tabs_->currentWidget()))
                                       page->setColumns(columns);
                               });
    viewMenu->addSeparator();
    for (auto* dock : {deviceDock_, propertyDock_, channelDock_, recordDock_, alarmDock_, sequenceDock_, logDock_, learnDock_})
        viewMenu->addAction(dock->toggleViewAction());
    viewMenu->addSeparator();
    viewMenu->addAction(tr("顯示選項…"), this, [this] { showOptionsDialog(this); });
    {
        // Language / 語言: takes effect at the next start
        auto* languageMenu = viewMenu->addMenu(QStringLiteral("Language / 語言"));
        auto* group = new QActionGroup(this);
        const QString current = QSettings().value(QStringLiteral("language"), QStringLiteral("zh_TW")).toString();
        for (const auto& entry : {std::make_pair(QStringLiteral("zh_TW"), QStringLiteral("繁體中文")), std::make_pair(QStringLiteral("en"), QStringLiteral("English"))})
        {
            auto* action = languageMenu->addAction(entry.second);
            action->setCheckable(true);
            action->setChecked(current.startsWith(entry.first.left(2)));
            group->addAction(action);
            const QString code = entry.first;
            connect(action, &QAction::triggered, this,
                    [this, code]
                    {
                        QSettings().setValue(QStringLiteral("language"), code);
                        QMessageBox::information(this, QStringLiteral("Language / 語言"), QStringLiteral("Restart openDAQ Studio to apply the language.\n請重新啟動 openDAQ Studio 套用語言。"));
                    });
        }
    }
    themeAction_ = viewMenu->addAction(tr("深色主題"));
    themeAction_->setCheckable(true);
    themeAction_->setChecked(Theme::instance().dark());
    themeAction_->setToolTip(tr("切換深色或淺色主題"));
    connect(themeAction_, &QAction::toggled, this,
            [](bool dark)
            {
                Theme::instance().apply(dark);
                QSettings().setValue(QStringLiteral("darkTheme"), dark);
            });

    auto* helpMenu = menuBar()->addMenu(tr("說明(&H)"));
    explainAction_ = helpMenu->addAction(tr("說明模式：點畫面看程式寫法"));
    explainAction_->setIconText(tr("說明模式"));
    explainAction_->setToolTip(tr("開啟後，點畫面上的任何地方，就會說明那個部分的程式怎麼寫（Esc 離開）"));
    explainAction_->setCheckable(true);
    explainAction_->setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F1));
    auto* topicsMenu = helpMenu->addMenu(tr("說明主題"));
    for (const auto& topic : LearnLibrary::instance().topics())
    {
        const QString id = topic.id;
        topicsMenu->addAction(topic.title, this, [this, id] { explain(id); });
    }
    helpMenu->addSeparator();
    helpMenu->addAction(tr("使用手冊（含影片）"), this, [this] { openManual(QStringLiteral("html")); });
    helpMenu->addAction(tr("使用手冊（PDF，可列印）"), this, [this] { openManual(QStringLiteral("pdf")); });
    helpMenu->addSeparator();
    helpMenu->addAction(tr("關於 openDAQ Studio(&A)"), this, &MainWindow::showAbout);

    auto* toolbar = addToolBar(tr("主工具列"));
    toolbar->setObjectName(QStringLiteral("mainToolbar"));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolbar->setIconSize({20, 20});
    toolbar->setMovable(false);
    toolbar->addAction(startAction_);
    toolbar->addAction(stopAction_);
    toolbar->addSeparator();
    toolbar->addAction(addAction_);
    toolbar->addAction(simulateAction_);
    toolbar->addAction(removeAction_);
    toolbar->addAction(refreshAction_);
    auto* spacer = new QWidget(toolbar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolbar->addWidget(spacer);
    toolbar->addAction(explainAction_);
    toolbar->addAction(themeAction_);
    toolbar->widgetForAction(explainAction_)->setProperty("explainToggle", true);
}

void MainWindow::createStatusBar()
{
    stateLabel_ = new QLabel(this);
    ratesLabel_ = new QLabel(this);
    ratesLabel_->setProperty("muted", true);
    gapLabel_ = new QLabel(this);
    alarmLabel_ = new QLabel(this);
    for (auto* label : {stateLabel_, ratesLabel_, gapLabel_, alarmLabel_})
    {
        label->setContentsMargins(8, 3, 8, 3);
        label->setTextFormat(Qt::RichText);
        statusBar()->addWidget(label);
    }
    auto* version = new QLabel(tr("openDAQ %1").arg(DaqSession::sdkVersion()), this);
    version->setProperty("muted", true);
    version->setContentsMargins(8, 3, 8, 3);
    userLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(userLabel_);
    statusBar()->addPermanentWidget(version);
    statusBar()->setSizeGripEnabled(false);
}

QWidget* MainWindow::createWelcomePage()
{
    auto* page = new QWidget(this);
    auto* outer = new QVBoxLayout(page);
    outer->addStretch(1);
    auto* card = new QFrame(page);
    card->setProperty("card", true);
    card->setMaximumWidth(620);
    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(32, 26, 32, 26);
    layout->setSpacing(12);

    auto* heading = new QLabel(tr("先連上一台裝置"), card);
    heading->setProperty("heading", true);
    layout->addWidget(heading);
    auto* text = new QLabel(tr("沒有硬體也可以用模擬裝置試用所有功能。"), card);
    text->setProperty("muted", true);
    text->setWordWrap(true);
    layout->addWidget(text);

    auto* buttons = new QHBoxLayout();
    auto* simulate = new QPushButton(tr("用模擬裝置開始"), card);
    simulate->setProperty("primary", true);
    auto* add = new QPushButton(tr("搜尋或輸入裝置…"), card);
    for (auto* button : {simulate, add})
    {
        button->setMinimumHeight(38);
        buttons->addWidget(button);
    }
    buttons->addStretch(1);
    layout->addLayout(buttons);
    connect(simulate, &QPushButton::clicked, this,
            [this]
            {
                addSimulatedDevice();
                startAcquisition();
            });
    connect(add, &QPushButton::clicked, this, &MainWindow::addDevice);

    layout->addSpacing(10);
    auto* learnHeading = new QLabel(tr("想學 openDAQ 程式怎麼寫？"), card);
    learnHeading->setProperty("cardTitle", true);
    layout->addWidget(learnHeading);
    auto* learnText = new QLabel(tr("在畫面任何地方按右鍵，選「說明」，就能看到那個部分的寫法、可以直接執行的 C++ 和 Python 範例，以及 openDAQ Studio 自己的原始碼。"), card);
    learnText->setWordWrap(true);
    layout->addWidget(learnText);
    auto* links = new QGridLayout();
    links->setHorizontalSpacing(16);
    links->setVerticalSpacing(0);
    const QStringList topics{QStringLiteral("overview"), QStringLiteral("add-device"), QStringLiteral("acquisition"),
                             QStringLiteral("properties"), QStringLiteral("function-block"), QStringLiteral("develop-module")};
    for (int i = 0; i < topics.size(); ++i)
    {
        const QString id = topics[i];
        auto* link = new QPushButton(LearnLibrary::instance().topic(id).title, card);
        link->setProperty("link", true);
        link->setCursor(Qt::PointingHandCursor);
        connect(link, &QPushButton::clicked, this, [this, id] { explain(id); });
        links->addWidget(link, i / 2, i % 2, Qt::AlignLeft);
    }
    links->setColumnStretch(1, 1);
    layout->addLayout(links);

    auto* row = new QHBoxLayout();
    row->addStretch(1);
    row->addWidget(card, 10);
    row->addStretch(1);
    outer->addLayout(row);
    outer->addStretch(2);
    auto* logos = new LogoStrip(44, page);
    outer->addWidget(logos, 0, Qt::AlignHCenter);
    return page;
}

void MainWindow::updateIcons()
{
    const auto& colors = Theme::colors();
    startAction_->setIcon(Theme::icon(QStringLiteral("play"), colors.good));
    stopAction_->setIcon(Theme::icon(QStringLiteral("stop"), colors.danger));
    addAction_->setIcon(Theme::icon(QStringLiteral("add")));
    simulateAction_->setIcon(Theme::icon(QStringLiteral("simulate")));
    removeAction_->setIcon(Theme::icon(QStringLiteral("remove")));
    refreshAction_->setIcon(Theme::icon(QStringLiteral("refresh")));
    explainAction_->setIcon(Theme::icon(QStringLiteral("explain"), colors.accent));
    themeAction_->setIcon(Theme::icon(QStringLiteral("theme")));
    if (tree_->topLevelItemCount() > 0)
        refreshTree();
    updateStatus();
}

// -------------------------------------------------------------------- help

// [learn:register-help]
void MainWindow::registerHelp()
{
    connect(learnController_, &LearnController::explainRequested, this, &MainWindow::explain);
    connect(explainAction_, &QAction::toggled, learnController_, &LearnController::setExplainMode);
    connect(learnController_, &LearnController::explainModeChanged, this,
            [this](bool on)
            {
                explainAction_->setChecked(on);
                statusBar()->showMessage(on ? tr("說明模式：點一下想了解的地方，按 Esc 離開") : QString());
            });
    learnController_->exclude(learnDock_);

    // Device tree: the example uses the device that was clicked
    learnController_->attach(
        tree_,
        [this](const QPoint& pos)
        {
            const auto* item = tree_->itemAt(tree_->viewport()->mapFrom(tree_, pos));
            return LearnRequest{QStringLiteral("device-tree"), valuesForItem(item)};
        },
        [this](QMenu& menu, const QPoint& pos)
        {
            auto* item = tree_->itemAt(tree_->viewport()->mapFrom(tree_, pos));
            if (item)
            {
                tree_->setCurrentItem(item);
                menu.addAction(Theme::icon(QStringLiteral("remove")), tr("移除這台裝置"), this, &MainWindow::removeSelectedDevice)
                    ->setEnabled(allowed(Permission::ManageDevices));
            }
            menu.addAction(addAction_);
            menu.addAction(simulateAction_);
        });
    learnController_->attach(properties_,
                             [this](const QPoint& pos)
                             {
                                 auto values = valuesForItem(tree_->currentItem());
                                 const auto property = properties_->propertyAt(pos);
                                 const auto* item = tree_->currentItem();
                                 // The example changes the first channel
                                 if (!property.first.isEmpty() && item && item->data(0, KindRole).toString() == QLatin1String("channel"))
                                 {
                                     values[QStringLiteral("propertyName")] = property.first;
                                     values[QStringLiteral("newValue")] = property.second;
                                 }
                                 return LearnRequest{QStringLiteral("properties"), values};
                             });
    learnController_->attach(
        channelTable_,
        [this](const QPoint& pos)
        {
            const auto hit = channelTable_->hit(pos);
            LearnRequest request{hit.topic, {}};
            if (hit.channel)
            {
                request.values = valuesForChannel(hit.channel->id);
                request.values[QStringLiteral("scaleA")] = QString::number(hit.channel->scaleA.load());
                request.values[QStringLiteral("scaleB")] = QString::number(hit.channel->scaleB.load());
            }
            return request;
        },
        [this](QMenu& menu, const QPoint& pos) { channelTable_->fillMenu(menu, pos); });
    learnController_->attach(
        log_, [](const QPoint&) { return LearnRequest{QStringLiteral("troubleshooting"), {}}; },
        [this](QMenu& menu, const QPoint&)
        {
            menu.addAction(tr("複製全部"), log_,
                           [this]
                           {
                               log_->selectAll();
                               log_->copy();
                           });
            menu.addAction(tr("清除紀錄"), log_, &QPlainTextEdit::clear);
        });
    learnController_->attach(recordingPanel_,
                             [this](const QPoint&)
                             {
                                 const auto channels = registry_->deviceChannels();
                                 return LearnRequest{QStringLiteral("recording"),
                                                     channels.empty() ? LearnValues() : valuesForChannel(channels.front()->id)};
                             });
    learnController_->attach(alarmPanel_, QStringLiteral("alarms"));
    learnController_->attach(sequencePanel_, QStringLiteral("test-sequence"));
    learnController_->attach(statusBar(), QStringLiteral("data-gaps"));
    learnController_->attach(welcome_, QStringLiteral("overview"));

    auto* toolbar = findChild<QToolBar*>(QStringLiteral("mainToolbar"));
    const QVector<QPair<QAction*, const char*>> buttons = {
        {startAction_, "acquisition"},  {stopAction_, "acquisition"},   {addAction_, "add-device"},
        {simulateAction_, "add-device"}, {removeAction_, "device-tree"}, {refreshAction_, "device-tree"}};
    for (const auto& button : buttons)
        learnController_->attach(toolbar->widgetForAction(button.first), QString::fromLatin1(button.second));
    learnController_->attach(toolbar, QStringLiteral("overview"));

    // F1 explains the part under the mouse
    auto* shortcut = new QShortcut(QKeySequence(Qt::Key_F1), this);
    connect(shortcut, &QShortcut::activated, this,
            [this]
            {
                const auto request = learnController_->requestAt(QApplication::widgetAt(QCursor::pos()), QCursor::pos());
                explain(request.topic.isEmpty() ? QStringLiteral("overview") : request.topic, request.values);
            });
}
// [/learn:register-help]

void MainWindow::attachPanelHelp(DashboardPage* page)
{
    for (auto* panel : page->findChildren<DashboardPanel*>())
        learnController_->attach(
            panel,
            [this, panel](const QPoint& pos)
            {
                auto channel = panel->channelAt(pos);
                const auto channels = panel->channels();
                if (!channel && !channels.empty())
                    channel = channels.front();
                return LearnRequest{panel->learnTopic(), channel ? valuesForChannel(channel->id) : LearnValues()};
            },
            [panel](QMenu& menu, const QPoint& pos) { panel->fillMenu(menu, pos); });
}

void MainWindow::explain(const QString& topic, const LearnValues& values)
{
    learnPanel_->showTopic(topic, values);
    learnDock_->show();
    learnDock_->raise();
}

LearnValues MainWindow::valuesForChannel(const QString& channelId) const
{
    if (!session_)
        return {};
    for (const auto& device : session_->devices())
        for (const auto& group : device.groups)
            for (const auto& signal : group.signalList)
                if (!signal.isDomainSignal && signal.globalId == channelId)
                    return {{QStringLiteral("connection"), device.connectionString}, {QStringLiteral("signal"), signal.name}};
    return {};
}

LearnValues MainWindow::valuesForItem(const QTreeWidgetItem* item) const
{
    if (!item)
        return {};
    const auto values = valuesForChannel(item->data(0, GlobalIdRole).toString());
    if (!values.isEmpty())
        return values;
    while (item->parent())
        item = item->parent();
    // The first signal of the device: the default name would not exist on other devices
    const QString id = item->data(0, GlobalIdRole).toString();
    for (const auto& device : session_->devices())
        if (device.globalId == id)
            for (const auto& group : device.groups)
                for (const auto& signal : group.signalList)
                    if (!signal.isDomainSignal)
                        return valuesForChannel(signal.globalId);
    return {{QStringLiteral("connection"), item->text(1)}};
}

// ----------------------------------------------------------------- devices

void MainWindow::addDevice()
{
    if (!session_ || !allowed(Permission::ManageDevices))
        return;
    AddDeviceDialog dialog(*session_, this);
    if (dialog.exec() == QDialog::Accepted && !dialog.connectionString().isEmpty())
        connectTo(dialog.connectionString());
}

void MainWindow::addSimulatedDevice()
{
    if (!session_ || !allowed(Permission::ManageDevices))
        return;
    // The reference device module provides simulated devices daqref://device0 and daqref://device1.
    QStringList connected;
    for (const auto& device : session_->devices())
        connected.push_back(device.connectionString);
    for (int i = 0; i < 2; ++i)
    {
        const QString connection = QStringLiteral("daqref://device%1").arg(i);
        if (!connected.contains(connection))
        {
            connectTo(connection);
            return;
        }
    }
    log(tr("兩台模擬裝置（daqref://device0、daqref://device1）都已加入。"));
}

void MainWindow::connectTo(const QString& connectionString)
{
    if (!session_)
        return;
    lostConnections_.removeAll(connectionString);  // connected by hand: no need to reconnect it automatically
    log(tr("連線中：%1").arg(connectionString));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    try
    {
        session_->addDevice(connectionString);
        log(tr("已連線：%1").arg(connectionString));
    }
    catch (const std::exception& e)
    {
        const QString message = QString::fromLocal8Bit(e.what());
        log(tr("連線失敗：%1（%2）").arg(connectionString, message));
        QApplication::restoreOverrideCursor();
        QMessageBox::warning(this, tr("連線失敗"), tr("無法連線到 %1\n\n%2").arg(connectionString, message));
        refreshTree();
        return;
    }
    QApplication::restoreOverrideCursor();
    refreshTree();
}

void MainWindow::removeSelectedDevice()
{
    if (!session_ || !allowed(Permission::ManageDevices))
        return;
    auto* item = tree_->currentItem();
    while (item && item->data(0, KindRole).toString() != QLatin1String("device"))
        item = item->parent();
    if (!item)
    {
        if (!lostConnections_.isEmpty())
        {
            log(tr("已放棄重新連線：%1").arg(lostConnections_.join(QStringLiteral("、"))));
            lostConnections_.clear();
            resumeAfterReconnect_ = false;
            updateStatus();
            return;
        }
        log(tr("請先在左側選取要移除的裝置。"));
        return;
    }
    const QString id = item->data(0, GlobalIdRole).toString();
    session_->removeDevice(id);
    log(tr("已移除裝置：%1").arg(id));
    refreshTree();
}

void MainWindow::removeAllDevices()
{
    if (!session_)
        return;
    session_->removeAllDevices();
    lostConnections_.clear();
    resumeAfterReconnect_ = false;
    log(tr("已移除全部裝置。"));
    refreshTree();
}

void MainWindow::refreshTree()
{
    const QString selected = tree_->currentItem() ? tree_->currentItem()->data(0, GlobalIdRole).toString() : QString();
    tree_->clear();
    properties_->clear();
    if (!session_)
        return;

    const auto addSignalItem = [this](QTreeWidgetItem* parent, const SignalSnapshot& signal)
    {
        QString description = signal.sampleType;
        if (!signal.unit.isEmpty())
            description += QStringLiteral(" [%1]").arg(signal.unit);
        if (signal.isDomainSignal)
            description += tr("（時間軸）");
        auto* signalItem = new QTreeWidgetItem(parent, {signal.name, description});
        signalItem->setIcon(0, Theme::icon(QStringLiteral("signal"), Theme::colors().textMuted));
        signalItem->setData(0, KindRole, QStringLiteral("signal"));
        signalItem->setData(0, GlobalIdRole, signal.globalId);
        signalItem->setData(0, PropertiesRole,
                            pairs({{tr("類型"), signal.isDomainSignal ? tr("時間軸訊號") : tr("訊號")},
                                   {tr("名稱"), signal.name},
                                   {tr("資料型別"), signal.sampleType},
                                   {tr("單位"), signal.unit},
                                   {tr("Global ID"), signal.globalId}}));
    };

    int channelCount = 0;
    int signalCount = 0;
    for (const auto& device : session_->devices())
    {
        auto* deviceItem = new QTreeWidgetItem(tree_, {device.name, device.connectionString});
        deviceItem->setIcon(0, Theme::icon(QStringLiteral("device"), Theme::colors().accent));
        deviceItem->setData(0, KindRole, QStringLiteral("device"));
        deviceItem->setData(0, GlobalIdRole, device.globalId);
        deviceItem->setData(0, PropertiesRole,
                            pairs({{tr("類型"), tr("裝置")},
                                   {tr("名稱"), device.name},
                                   {tr("連線字串"), device.connectionString},
                                   {tr("製造商"), device.manufacturer},
                                   {tr("型號"), device.model},
                                   {tr("序號"), device.serialNumber},
                                   {tr("訊號數"), QString::number(device.signalCount())},
                                   {tr("Global ID"), device.globalId}}));

        for (const auto& group : device.groups)
        {
            QTreeWidgetItem* parent = deviceItem;
            if (group.kind != QLatin1String("device"))
            {
                if (group.kind == QLatin1String("channel"))
                    ++channelCount;
                parent = new QTreeWidgetItem(deviceItem, {group.name, group.active ? tr("啟用") : tr("停用")});
                parent->setIcon(0, Theme::icon(group.kind == QLatin1String("channel") ? QStringLiteral("channel") : QStringLiteral("function"), Theme::colors().text));
                parent->setData(0, KindRole, group.kind);
                parent->setData(0, GlobalIdRole, group.globalId);
                parent->setData(0, PropertiesRole,
                                pairs({{tr("類型"), group.kind == QLatin1String("channel") ? tr("通道") : tr("功能方塊")},
                                       {tr("名稱"), group.name},
                                       {tr("訊號數"), QString::number(group.signalList.size())},
                                       {tr("Global ID"), group.globalId}}));
            }
            for (const auto& signal : group.signalList)
            {
                addSignalItem(parent, signal);
                if (!signal.isDomainSignal)
                    ++signalCount;
            }
        }
        deviceItem->setExpanded(true);
    }
    auto* current = tree_->topLevelItem(0);
    for (QTreeWidgetItemIterator it(tree_); *it; ++it)
        if ((*it)->data(0, GlobalIdRole).toString() == selected)
            current = *it;
    if (current)
        tree_->setCurrentItem(current);
    registry_->refresh(session_->devices());
    log(tr("裝置清單已更新：%1 個裝置、%2 個通道、%3 個訊號")
            .arg(tree_->topLevelItemCount())
            .arg(channelCount)
            .arg(signalCount));
    updateStatus();
}

void MainWindow::showSelectedProperties()
{
    const auto* item = tree_->currentItem();
    if (!item)
    {
        properties_->clear();
        return;
    }
    PropertyPanel::Info info;
    for (const auto& entry : item->data(0, PropertiesRole).toList())
    {
        const auto pair = entry.toStringList();
        info.push_back({pair.value(0), pair.value(1)});
    }
    properties_->showComponent(item->data(0, GlobalIdRole).toString(), info);
}

// The manuals are in the folder "manual" next to the program, one per language. The language of the window comes first.
void MainWindow::openManual(const QString& extension)
{
    QStringList languages{QStringLiteral("zh-TW"), QStringLiteral("en")};
    if (tr("zh-TW", "language of the manual: zh-TW or en") == QLatin1String("en"))
        std::swap(languages[0], languages[1]);
    const QDir folder(QCoreApplication::applicationDirPath() + QStringLiteral("/manual"));
    for (const auto& language : languages)
    {
        const QString path = folder.filePath(QStringLiteral("openDAQ_Studio_Manual_%1.%2").arg(language, extension));
        if (!QFile::exists(path))
            continue;
        if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path)))
            QMessageBox::warning(this, tr("使用手冊"), tr("沒有程式可以開啟這個檔案：\n%1").arg(QDir::toNativeSeparators(path)));
        return;
    }
    QMessageBox::information(this, tr("使用手冊"), tr("找不到使用手冊，應該在這個資料夾：\n%1").arg(QDir::toNativeSeparators(folder.path())));
}

void MainWindow::showAbout()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("關於 openDAQ Studio"));
    auto* layout = new QVBoxLayout(&dlg);
    layout->addWidget(new LogoStrip(48, &dlg), 0, Qt::AlignHCenter);
    auto* text = new QLabel(tr("<b>openDAQ Studio %1</b><br>以 openDAQ SDK %2 與 Qt %3 建置的量測軟體。<br><br>"
                               "可連線模擬裝置或 openDAQ 網路裝置，即時顯示波形與數值。")
                                .arg(QApplication::applicationVersion(), DaqSession::sdkVersion(), QString::fromLatin1(qVersion())),
                            &dlg);
    text->setWordWrap(true);
    layout->addWidget(text);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::accept);
    dlg.exec();
}

void MainWindow::log(const QString& message)
{
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    log_->appendPlainText(QStringLiteral("[%1] %2").arg(time, message));
}

void MainWindow::updateStatus()
{
    const int devices = tree_->topLevelItemCount();
    const bool running = engine_->running();
    if (pages_)
        pages_->setCurrentWidget(devices > 0 || !lostConnections_.isEmpty() || tabs_->count() > 1 ? static_cast<QWidget*>(tabs_) : welcome_);
    startAction_->setEnabled(devices > 0 && !running);
    stopAction_->setEnabled(running);
    removeAction_->setEnabled((devices > 0 || !lostConnections_.isEmpty()) && allowed(Permission::ManageDevices));

    const auto& colors = Theme::colors();
    const auto dot = [](const QColor& color, const QString& text)
    { return QStringLiteral("<span style=\"color:%1\">●</span>&nbsp; %2").arg(color.name(), text.toHtmlEscaped()); };
    if (!lostConnections_.isEmpty())
        stateLabel_->setText(dot(colors.warning, tr("連線中斷，重新連線中…（已嘗試 %1 次）").arg(reconnectAttempts_)));
    else if (running)
        stateLabel_->setText(dot(colors.good, tr("擷取中")));
    else if (devices > 0)
        stateLabel_->setText(dot(colors.textMuted, tr("已連線 %1 台裝置，未擷取").arg(devices)));
    else
        stateLabel_->setText(dot(colors.textMuted, tr("未連線")));

    const auto channels = registry_->deviceChannels();
    quint64 gaps = 0, lost = 0;
    double total = 0;
    for (const auto& c : channels)
    {
        gaps += c->gapCount;
        lost += c->lostSamples;
        total += engine_->measuredRate(c->id);
    }
    ratesLabel_->setVisible(running);
    ratesLabel_->setText(tr("%1 個通道，合計 %2").arg(channels.size()).arg(rateText(total)));
    QStringList rates;
    for (const auto& c : channels)
        rates << QStringLiteral("%1: %2").arg(c->name.toHtmlEscaped(), rateText(engine_->measuredRate(c->id)));
    ratesLabel_->setToolTip(rates.join(QStringLiteral("<br>")));

    gapLabel_->setVisible(running || gaps > 0);
    gapLabel_->setText(gaps > 0 ? dot(colors.warning, tr("資料缺漏 %1 次，共 %2 筆").arg(gaps).arg(lost))
                                : dot(colors.good, tr("資料沒有缺漏")));
}

}  // namespace daq_studio

namespace daq_studio
{

bool MainWindow::allowed(Permission permission) const
{
    // Nobody to log in (no users defined) or no store at all: everything is allowed.
    if (!userStore_ || !userStore_->hasUsers() || !user_)
        return true;
    return roleAllows(user_->role, permission);
}

void MainWindow::setCurrentUser(const std::optional<UserInfo>& user)
{
    user_ = user;
    const bool devices = allowed(Permission::ManageDevices);
    for (auto* a : {addAction_, simulateAction_, removeAction_, removeAllAction_})
        if (a)
            a->setEnabled(devices);
    if (openProjectAction_)
        openProjectAction_->setEnabled(allowed(Permission::ProjectFiles));
    if (mathAction_)
        mathAction_->setEnabled(allowed(Permission::EditMath));
    if (usersAction_)
        usersAction_->setEnabled(allowed(Permission::ManageUsers));
    if (switchUserAction_)
        switchUserAction_->setEnabled(userStore_ && userStore_->hasUsers());
    if (channelTable_)
        channelTable_->setEnabled(allowed(Permission::EditChannels));
    if (propertyDock_)
        propertyDock_->setEnabled(allowed(Permission::EditChannels));
    if (recordingPanel_)
        recordingPanel_->setEnabled(allowed(Permission::Record));
    if (sequencePanel_)
        sequencePanel_->setEnabled(allowed(Permission::RunSequence));
    updateStatus();
    if (userLabel_)
        userLabel_->setText(user_ && userStore_ && userStore_->hasUsers() ? tr("使用者：%1（%2）").arg(user_->name, roleName(user_->role)) : QString());
}

void MainWindow::manageUsers()
{
    if (!userStore_ || !allowed(Permission::ManageUsers))
        return;
    UserManagerDialog dlg(*userStore_, user_ ? user_->name : QString(), this);
    dlg.exec();
    if (!userStore_->hasUsers())
        user_.reset();
    setCurrentUser(user_);
}

void MainWindow::switchUser()
{
    if (!userStore_ || !userStore_->hasUsers())
        return;
    if (const auto u = runLoginDialog(*userStore_, this))
        setCurrentUser(u);
}

void MainWindow::exportReport()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("產生 PDF 報表"));
    auto* form = new QFormLayout(&dlg);
    auto* title = new QLineEdit(tr("量測報表"), &dlg);
    auto* operatorName = new QLineEdit(user_ ? user_->name : QString(), &dlg);
    auto* notes = new QPlainTextEdit(&dlg);
    notes->setFixedHeight(90);
    form->addRow(tr("標題"), title);
    form->addRow(tr("操作人員"), operatorName);
    form->addRow(tr("備註"), notes);
    form->addRow(new QLabel(tr("報表內容：目前分頁的畫面與統計、警報紀錄、最近一次測試程序結果。"), &dlg));
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted)
        return;
    const QString path = QFileDialog::getSaveFileName(this, tr("儲存報表"), QStringLiteral("report.pdf"), tr("PDF (*.pdf)"));
    if (path.isEmpty())
        return;

    ReportData data;
    data.title = title->text();
    data.operatorName = operatorName->text();
    data.notes = notes->toPlainText();
    QWidget* current = tabs_->currentWidget();
    if (auto* playback = qobject_cast<PlaybackPage*>(current))
    {
        data.sourceFile = playback->path();
        data.plot = playback->plot()->grab().toImage();
        const bool gapStats = AppOptions::instance().gapStatistics();
        data.statHeader = {tr("通道"), tr("單位"), tr("最小"), tr("最大"), tr("平均"), tr("RMS"), tr("峰對峰"), tr("點數")};
        if (gapStats)
            data.statHeader << tr("缺漏次數") << tr("缺漏時間");
        for (const auto& r : playback->rows())
        {
            QStringList row{r.name, r.unit, QString::number(r.min, 'g', 6), QString::number(r.max, 'g', 6), QString::number(r.mean, 'g', 6),
                            QString::number(r.rms, 'g', 6), QString::number(r.pp, 'g', 6), QString::number(r.count)};
            if (gapStats)
                row << QString::number(r.gapCount) << tr("%1 s").arg(r.gapSeconds, 0, 'f', 3);
            data.statRows.push_back(row);
        }
    }
    else if (auto* page = qobject_cast<DashboardPage*>(current))
    {
        data.plot = page->picture();
    }
    {
        // One summary line per channel, then the latest events (a signal near a limit can raise thousands)
        struct Sum
        {
            int high = 0, low = 0;
            double worstHigh = 0.0, worstLow = 0.0;
            QString unit;
        };
        std::map<QString, Sum> sums;
        const auto events = alarms_->events();
        for (const auto& e : events)
        {
            if (e.cleared)
                continue;
            auto& s = sums[e.channel];
            s.unit = e.unit;
            if (e.high)
                s.worstHigh = s.high++ == 0 ? e.value : std::max(s.worstHigh, e.value);
            else
                s.worstLow = s.low++ == 0 ? e.value : std::min(s.worstLow, e.value);
        }
        for (const auto& [name, s] : sums)
            data.alarmLines << tr("%1：超過上限 %2 次（最大 %3 %5）、低於下限 %4 次（最小 %6 %5）")
                                   .arg(name, QString::number(s.high), QString::number(s.worstHigh, 'g', 6), QString::number(s.low), s.unit, QString::number(s.worstLow, 'g', 6));
        constexpr size_t MaxListed = 30;
        if (!events.empty())
            data.alarmLines << tr("最近的事件（共 %1 筆，列出最後 %2 筆）：").arg(events.size()).arg(std::min(events.size(), MaxListed));
        for (size_t i = events.size() > MaxListed ? events.size() - MaxListed : 0; i < events.size(); ++i)
        {
            const auto& e = events[i];
            data.alarmLines << QStringLiteral("%1  %2  %3 %4 %5 (%6 %7)")
                                   .arg(e.time.toString(QStringLiteral("HH:mm:ss")), e.channel, e.cleared ? tr("恢復正常") : (e.high ? tr("超過上限") : tr("低於下限")),
                                        QString::number(e.value, 'g', 6), e.unit, tr("限值"), QString::number(e.limit, 'g', 6));
        }
    }
    if (!sequencePanel_->runner().results().empty())
    {
        data.hasSequence = true;
        data.sequencePassed = sequencePanel_->runner().allPassed();
        data.sequenceLines = sequencePanel_->resultLines();
    }
    const QString error = writeReportPdf(path, data);
    if (!error.isEmpty())
        QMessageBox::warning(this, tr("無法產生報表"), error);
    else
        log(tr("已產生報表：%1").arg(path));
}

}  // namespace daq_studio
