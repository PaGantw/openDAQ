/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QElapsedTimer>
#include <QMainWindow>

#include <memory>
#include <optional>

#include "core/user_store.h"
#include "learn/learn_library.h"

class QAction;
class QDockWidget;
class QLabel;
class QPlainTextEdit;
class QStackedWidget;
class QTabWidget;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

namespace daq_studio
{

class AcquisitionEngine;
class ChannelRegistry;
class ChannelTableWidget;
class DaqSession;
class DashboardPage;
class DashboardPanel;
class LearnController;
class AlarmMonitor;
class AlarmPanel;
class LearnPanel;
class MathEngine;
class Recorder;
class RecordingPanel;
class SequencePanel;
class PropertyPanel;

// Main window: devices and their properties (left), plots and values (center), channel table and log (bottom)
// and the help panel (right, opened with "explain"). Layout, theme and channel settings are kept in QSettings.
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const QString& modulePath, QWidget* parent = nullptr);
    ~MainWindow() override;

    // Connects to a device and refreshes the tree; errors are shown to the user.
    void connectTo(const QString& connectionString);
    // Starts acquisition of all visible device channels (no-op when already running).
    void startAcquisition();
    // Opens a recorded CSV/TDMS file on a new tab; returns an empty string on success, otherwise the error.
    QString openRecordingFile(const QString& path);
    // Project files (.daqproj): connected devices, channel settings, math channels and dashboard tabs.
    // Both return an empty string on success, otherwise a readable error.
    QString saveProjectFile(const QString& path);
    QString loadProjectFile(const QString& path);
    void addDashboardTab();
    // Login: with a user store that has users, permissions of the role apply. Without users everything is allowed.
    void setUserStore(UserStore* store) { userStore_ = store; }
    void setCurrentUser(const std::optional<UserInfo>& user);
    bool allowed(Permission permission) const;
    void explain(const QString& topic, const LearnValues& values = {});

    LearnController* learnController() const { return learnController_; }
    LearnPanel* learnPanel() const { return learnPanel_; }
    ChannelRegistry& registry() { return *registry_; }
    AcquisitionEngine& engine() { return *engine_; }

protected:
    void closeEvent(QCloseEvent* event) override;

private Q_SLOTS:
    void addDevice();
    void addSimulatedDevice();
    void removeSelectedDevice();
    void removeAllDevices();
    void refreshTree();
    void showSelectedProperties();
    void showAbout();
    void openManual(const QString& extension);
    void toggleAcquisition();
    void restartIfRunning();
    void tick();
    void addPanelToCurrentPage(const QString& typeId);
    void addMathChannel();
    void openRecording();
    void saveProject();
    void openProject();
    void exportReport();
    void manageUsers();
    void switchUser();

private:
    void createActions();
    void createDocks();
    void createStatusBar();
    QWidget* createWelcomePage();
    void registerHelp();
    void attachPanelHelp(DashboardPage* page);
    DashboardPage* createDashboardPage();
    void updateIcons();
    void updateStatus();
    void reportGaps();
    // Lost LT streaming connection: stop, drop the dead devices and keep trying to connect again (see tick()).
    void checkConnection();
    void tryReconnect();
    void saveSettings();
    void log(const QString& message);

    LearnValues valuesForChannel(const QString& channelId) const;
    LearnValues valuesForItem(const QTreeWidgetItem* item) const;

    std::unique_ptr<DaqSession> session_;
    std::unique_ptr<ChannelRegistry> registry_;
    std::unique_ptr<AcquisitionEngine> engine_;
    std::unique_ptr<Recorder> recorder_;
    std::unique_ptr<MathEngine> math_;
    std::unique_ptr<AlarmMonitor> alarms_;
    AlarmPanel* alarmPanel_ = nullptr;
    QDockWidget* alarmDock_ = nullptr;
    QLabel* alarmLabel_ = nullptr;
    RecordingPanel* recordingPanel_ = nullptr;
    SequencePanel* sequencePanel_ = nullptr;
    QDockWidget* sequenceDock_ = nullptr;
    UserStore* userStore_ = nullptr;
    std::optional<UserInfo> user_;
    QLabel* userLabel_ = nullptr;
    QAction* openProjectAction_ = nullptr;
    QAction* mathAction_ = nullptr;
    QAction* usersAction_ = nullptr;
    QAction* switchUserAction_ = nullptr;
    QAction* removeAllAction_ = nullptr;
    QDockWidget* recordDock_ = nullptr;

    LearnController* learnController_ = nullptr;
    LearnPanel* learnPanel_ = nullptr;
    QStackedWidget* pages_ = nullptr;
    QWidget* welcome_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    PropertyPanel* properties_ = nullptr;
    ChannelTableWidget* channelTable_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QDockWidget* deviceDock_ = nullptr;
    QDockWidget* propertyDock_ = nullptr;
    QDockWidget* channelDock_ = nullptr;
    QDockWidget* logDock_ = nullptr;
    QDockWidget* learnDock_ = nullptr;

    QAction* addAction_ = nullptr;
    QAction* simulateAction_ = nullptr;
    QAction* removeAction_ = nullptr;
    QAction* refreshAction_ = nullptr;
    QAction* startAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QAction* explainAction_ = nullptr;
    QAction* themeAction_ = nullptr;

    QLabel* stateLabel_ = nullptr;
    QLabel* ratesLabel_ = nullptr;
    QLabel* gapLabel_ = nullptr;

    QTimer* timer_ = nullptr;
    QTimer* saveTimer_ = nullptr;
    QElapsedTimer sinceStatus_;
    QElapsedTimer sinceGapLog_;
    quint64 loggedGaps_ = 0;
    bool restartPending_ = false;

    QStringList lostConnections_;         // connection strings that are being reconnected
    bool resumeAfterReconnect_ = false;   // acquisition was running when the connection was lost
    QElapsedTimer sinceReconnectTry_;
    int reconnectAttempts_ = 0;
    bool reachableFailureLogged_ = false;  // the device answered but did not give signals: said so once
};

}  // namespace daq_studio
