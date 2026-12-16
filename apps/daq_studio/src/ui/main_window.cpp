#include "ui/main_window.h"

#include <QApplication>
#include <QDateTime>
#include <QDockWidget>
#include <QHeaderView>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QMenu>
#include <QTabWidget>
#include <QTableWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>

#include <exception>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/daq_session.h"
#include "ui/channel_table_widget.h"
#include "ui/dashboard_page.h"
#include "ui/panels.h"
#include "ui/add_device_dialog.h"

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

QVariantList pairs(std::initializer_list<std::pair<QString, QString>> list)
{
    QVariantList result;
    for (const auto& p : list)
        result.push_back(QStringList{p.first, p.second});
    return result;
}

}  // namespace

MainWindow::MainWindow(const QString& modulePath, QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("DAQ Studio %1").arg(QApplication::applicationVersion()));
    resize(1200, 760);

    registry_ = std::make_unique<ChannelRegistry>();
    engine_ = std::make_unique<AcquisitionEngine>();
    tabs_ = new QTabWidget(this);
    tabs_->setTabsClosable(false);
    setCentralWidget(tabs_);

    properties_ = new QTableWidget(0, 2, this);
    properties_->setHorizontalHeaderLabels({tr("屬性"), tr("值")});
    properties_->horizontalHeader()->setStretchLastSection(true);
    properties_->verticalHeader()->setVisible(false);
    properties_->setEditTriggers(QAbstractItemView::NoEditTriggers);

    createDocks();
    createActions();

    statusLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(statusLabel_);

    log(tr("openDAQ SDK %1，模組路徑：%2").arg(DaqSession::sdkVersion(), modulePath));
    try
    {
        session_ = std::make_unique<DaqSession>(modulePath);
        for (const auto& line : session_->moduleDiagnostics())
            log(line);
        log(tr("openDAQ instance 已建立。使用「裝置 > 新增裝置」連線，或「加入模擬裝置」測試。"));
    }
    catch (const std::exception& e)
    {
        log(tr("錯誤：無法建立 openDAQ instance：%1").arg(QString::fromLocal8Bit(e.what())));
        QMessageBox::critical(this, tr("openDAQ 初始化失敗"), QString::fromLocal8Bit(e.what()));
    }
    AppContext ctx{registry_.get(), engine_.get(), session_.get()};
    auto* live = new DashboardPage(ctx, tabs_);
    live->setColumns(1);
    live->addPanel(QStringLiteral("yt"));
    live->addPanel(QStringLiteral("numeric"));
    tabs_->addTab(live, tr("即時"));

    connect(registry_.get(), &ChannelRegistry::channelsChanged, this, &MainWindow::restartIfRunning);
    connect(engine_.get(), &AcquisitionEngine::errorOccurred, this, [this](const QString& m) { log(tr("擷取錯誤：%1").arg(m)); });
    connect(engine_.get(), &AcquisitionEngine::stopped, this, [this]() { startAction_->setEnabled(true); stopAction_->setEnabled(false); });
    connect(engine_.get(), &AcquisitionEngine::started, this, [this]() { startAction_->setEnabled(false); stopAction_->setEnabled(true); });

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &MainWindow::tick);
    timer_->start(50);
    updateStatus();
}

MainWindow::~MainWindow()
{
    if (engine_)
        engine_->stop();
}

void MainWindow::tick()
{
    if (auto* page = qobject_cast<DashboardPage*>(tabs_->currentWidget()))
        page->refresh();
    if (engine_->running())
    {
        QStringList rates;
        for (const auto& c : registry_->deviceChannels())
            rates << QStringLiteral("%1: %2 S/s").arg(c->name).arg(engine_->measuredRate(c->id), 0, 'f', 0);
        statusLabel_->setText(tr("擷取中 ｜ ") + rates.join(QStringLiteral("  ")));
    }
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
            engine_->start(channels);
    });
}

void MainWindow::addPanelToCurrentPage(const QString& typeId)
{
    if (auto* page = qobject_cast<DashboardPage*>(tabs_->currentWidget()))
        page->addPanel(typeId);
}

void MainWindow::createDocks()
{
    tree_ = new QTreeWidget(this);
    tree_->setHeaderLabels({tr("名稱"), tr("說明")});
    tree_->header()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::showSelectedProperties);

    auto* treeDock = new QDockWidget(tr("裝置與通道"), this);
    treeDock->setObjectName(QStringLiteral("deviceDock"));
    treeDock->setWidget(tree_);
    addDockWidget(Qt::LeftDockWidgetArea, treeDock);

    log_ = new QPlainTextEdit(this);
    log_->setReadOnly(true);
    log_->setMaximumBlockCount(5000);

    auto* logDock = new QDockWidget(tr("訊息紀錄"), this);
    logDock->setObjectName(QStringLiteral("logDock"));
    logDock->setWidget(log_);
    addDockWidget(Qt::BottomDockWidgetArea, logDock);

    auto* tableDock = new QDockWidget(tr("通道表"), this);
    tableDock->setObjectName(QStringLiteral("channelDock"));
    tableDock->setWidget(new ChannelTableWidget(*registry_, this));
    addDockWidget(Qt::BottomDockWidgetArea, tableDock);
    tabifyDockWidget(tableDock, logDock);
    tableDock->raise();

    auto* propDock = new QDockWidget(tr("屬性"), this);
    propDock->setObjectName(QStringLiteral("propDock"));
    propDock->setWidget(properties_);
    addDockWidget(Qt::RightDockWidgetArea, propDock);

    resizeDocks({treeDock, propDock}, {300, 300}, Qt::Horizontal);
    resizeDocks({logDock}, {220}, Qt::Vertical);
}

void MainWindow::createActions()
{
    auto* fileMenu = menuBar()->addMenu(tr("檔案(&F)"));
    auto* quitAction = fileMenu->addAction(tr("結束(&X)"), this, &QWidget::close);
    quitAction->setShortcut(QKeySequence::Quit);

    auto* deviceMenu = menuBar()->addMenu(tr("裝置(&D)"));
    auto* addAction = deviceMenu->addAction(tr("新增裝置(&A)…"), this, &MainWindow::addDevice);
    addAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_N));
    auto* simAction = deviceMenu->addAction(tr("加入模擬裝置(&S)"), this, &MainWindow::addSimulatedDevice);
    deviceMenu->addSeparator();
    auto* removeAction = deviceMenu->addAction(tr("移除選取的裝置(&R)"), this, &MainWindow::removeSelectedDevice);
    deviceMenu->addAction(tr("移除全部裝置"), this, &MainWindow::removeAllDevices);
    deviceMenu->addSeparator();
    auto* refreshAction = deviceMenu->addAction(tr("重新整理(&F)"), this, &MainWindow::refreshTree);
    refreshAction->setShortcut(QKeySequence::Refresh);

    auto* helpMenu = menuBar()->addMenu(tr("說明(&H)"));
    helpMenu->addAction(tr("關於 DAQ Studio(&A)"), this, &MainWindow::showAbout);

    auto* toolbar = addToolBar(tr("主工具列"));
    toolbar->setObjectName(QStringLiteral("mainToolbar"));
    toolbar->setToolButtonStyle(Qt::ToolButtonTextOnly);
    toolbar->addAction(addAction);
    toolbar->addAction(simAction);
    toolbar->addAction(removeAction);
    toolbar->addSeparator();
    toolbar->addAction(refreshAction);
    toolbar->addSeparator();
    startAction_ = toolbar->addAction(tr("▶ 開始擷取"), this, &MainWindow::toggleAcquisition);
    startAction_->setShortcut(QKeySequence(Qt::Key_F5));
    stopAction_ = toolbar->addAction(tr("■ 停止"), this, &MainWindow::toggleAcquisition);
    stopAction_->setShortcut(QKeySequence(Qt::Key_F6));
    stopAction_->setEnabled(false);

    auto* viewMenu = menuBar()->addMenu(tr("檢視(&V)"));
    auto* addPanelMenu = viewMenu->addMenu(tr("新增顯示面板"));
    for (const auto& t : panelTypes())
    {
        const QString id = t.first;
        addPanelMenu->addAction(t.second, this, [this, id]() { addPanelToCurrentPage(id); });
    }
    auto* acqMenu = menuBar()->addMenu(tr("擷取(&A)"));
    acqMenu->addAction(startAction_);
    acqMenu->addAction(stopAction_);
}

void MainWindow::addDevice()
{
    if (!session_)
        return;
    AddDeviceDialog dialog(*session_, this);
    if (dialog.exec() == QDialog::Accepted && !dialog.connectionString().isEmpty())
        connectTo(dialog.connectionString());
}

void MainWindow::addSimulatedDevice()
{
    if (!session_)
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
    if (!session_)
        return;
    auto* item = tree_->currentItem();
    while (item && item->data(0, KindRole).toString() != QLatin1String("device"))
        item = item->parent();
    if (!item)
    {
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
    log(tr("已移除全部裝置。"));
    refreshTree();
}

void MainWindow::refreshTree()
{
    tree_->clear();
    properties_->setRowCount(0);
    if (!session_)
        return;

    const auto addSignalItem = [](QTreeWidgetItem* parent, const SignalSnapshot& signal)
    {
        QString description = signal.sampleType;
        if (!signal.unit.isEmpty())
            description += QStringLiteral(" [%1]").arg(signal.unit);
        if (signal.isDomainSignal)
            description += tr("（時間軸）");
        auto* signalItem = new QTreeWidgetItem(parent, {signal.name, description});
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
    if (tree_->topLevelItemCount() > 0)
        tree_->setCurrentItem(tree_->topLevelItem(0));
    registry_->refresh(session_->devices());
    log(tr("裝置清單已更新：%1 個裝置、%2 個通道、%3 個訊號")
            .arg(tree_->topLevelItemCount())
            .arg(channelCount)
            .arg(signalCount));
    updateStatus();
}

void MainWindow::showSelectedProperties()
{
    properties_->setRowCount(0);
    auto* item = tree_->currentItem();
    if (!item)
        return;
    const auto list = item->data(0, PropertiesRole).toList();
    const int rowCount = static_cast<int>(list.size());
    properties_->setRowCount(rowCount);
    for (int row = 0; row < rowCount; ++row)
    {
        const auto pair = list[row].toStringList();
        properties_->setItem(row, 0, new QTableWidgetItem(pair.value(0)));
        properties_->setItem(row, 1, new QTableWidgetItem(pair.value(1)));
    }
    properties_->resizeColumnToContents(0);
}

void MainWindow::showAbout()
{
    QMessageBox::about(this,
                       tr("關於 DAQ Studio"),
                       tr("<b>DAQ Studio %1</b><br>以 openDAQ SDK %2 與 Qt %3 建置的量測軟體。<br><br>"
                          "可連線模擬裝置或 openDAQ 網路裝置，即時顯示波形與數值。")
                           .arg(QApplication::applicationVersion(), DaqSession::sdkVersion(), QString::fromLatin1(qVersion())));
}

void MainWindow::log(const QString& message)
{
    const QString time = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    log_->appendPlainText(QStringLiteral("[%1] %2").arg(time, message));
}

void MainWindow::updateStatus()
{
    const int devices = tree_->topLevelItemCount();
    if (!engine_ || !engine_->running()) statusLabel_->setText(tr("openDAQ %1 ｜ 已連線裝置：%2").arg(DaqSession::sdkVersion()).arg(devices));
}

}  // namespace daq_studio
