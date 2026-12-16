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
#include <QTableWidget>
#include <QToolBar>
#include <QTreeWidget>

#include <exception>

#include "core/daq_session.h"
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

    properties_ = new QTableWidget(0, 2, this);
    properties_->setHorizontalHeaderLabels({tr("屬性"), tr("值")});
    properties_->horizontalHeader()->setStretchLastSection(true);
    properties_->verticalHeader()->setVisible(false);
    properties_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    setCentralWidget(properties_);

    createDocks();
    createActions();

    statusLabel_ = new QLabel(this);
    statusBar()->addPermanentWidget(statusLabel_);

    log(tr("openDAQ SDK %1，模組路徑：%2").arg(DaqSession::sdkVersion(), modulePath));
    try
    {
        session_ = std::make_unique<DaqSession>(modulePath);
        log(tr("openDAQ instance 已建立。使用「裝置 > 新增裝置」連線，或「加入模擬裝置」測試。"));
    }
    catch (const std::exception& e)
    {
        log(tr("錯誤：無法建立 openDAQ instance：%1").arg(QString::fromLocal8Bit(e.what())));
        QMessageBox::critical(this, tr("openDAQ 初始化失敗"), QString::fromLocal8Bit(e.what()));
    }
    updateStatus();
}

MainWindow::~MainWindow() = default;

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

    resizeDocks({treeDock}, {420}, Qt::Horizontal);
    resizeDocks({logDock}, {160}, Qt::Vertical);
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
    qsizetype signalCount = 0;  // signals that belong to a device itself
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
                                   {tr("通道數"), QString::number(device.channels.size())},
                                   {tr("裝置訊號數"), QString::number(device.signalList.size())},
                                   {tr("Global ID"), device.globalId}}));

        for (const auto& channel : device.channels)
        {
            ++channelCount;
            auto* channelItem = new QTreeWidgetItem(deviceItem, {channel.name, channel.active ? tr("啟用") : tr("停用")});
            channelItem->setData(0, KindRole, QStringLiteral("channel"));
            channelItem->setData(0, GlobalIdRole, channel.globalId);
            channelItem->setData(0, PropertiesRole,
                                 pairs({{tr("類型"), tr("通道")},
                                        {tr("名稱"), channel.name},
                                        {tr("狀態"), channel.active ? tr("啟用") : tr("停用")},
                                        {tr("訊號數"), QString::number(channel.signalList.size())},
                                        {tr("Global ID"), channel.globalId}}));

            for (const auto& signal : channel.signalList)
            {
                addSignalItem(channelItem, signal);
            }
        }
        for (const auto& signal : device.signalList)
            addSignalItem(deviceItem, signal);
        signalCount += device.signalList.size();
        deviceItem->setExpanded(true);
    }
    if (tree_->topLevelItemCount() > 0)
        tree_->setCurrentItem(tree_->topLevelItem(0));
    log(tr("裝置清單已更新：%1 個裝置、%2 個通道、%3 個裝置訊號")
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
                          "目前為 M0 專案骨架：可連線模擬裝置或 openDAQ 網路裝置，並列出通道與訊號。")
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
    statusLabel_->setText(tr("openDAQ %1 ｜ 已連線裝置：%2").arg(DaqSession::sdkVersion()).arg(devices));
}

}  // namespace daq_studio
