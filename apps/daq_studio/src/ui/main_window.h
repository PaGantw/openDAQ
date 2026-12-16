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

#include <QMainWindow>

#include <memory>

class QLabel;
class QPlainTextEdit;
class QTableWidget;
class QTabWidget;
class QTimer;
class QAction;
class QTreeWidget;
class QTreeWidgetItem;

namespace daq_studio
{

class DaqSession;
class ChannelRegistry;
class AcquisitionEngine;
class DashboardPage;

// M0 main window: device tree (left), property view (center), log (bottom).
// Live plots, recording and analysis are added in later milestones.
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

private Q_SLOTS:
    void addDevice();
    void addSimulatedDevice();
    void removeSelectedDevice();
    void removeAllDevices();
    void refreshTree();
    void showSelectedProperties();
    void showAbout();
    void toggleAcquisition();
    void restartIfRunning();
    void tick();
    void addPanelToCurrentPage(const QString& typeId);

private:
    void createActions();
    void createDocks();
    void log(const QString& message);
    void updateStatus();

    std::unique_ptr<DaqSession> session_;
    QTreeWidget* tree_ = nullptr;
    QTableWidget* properties_ = nullptr;
    QPlainTextEdit* log_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    std::unique_ptr<ChannelRegistry> registry_;
    std::unique_ptr<AcquisitionEngine> engine_;
    QTabWidget* tabs_ = nullptr;
    QAction* startAction_ = nullptr;
    QAction* stopAction_ = nullptr;
    QTimer* timer_ = nullptr;
    bool restartPending_ = false;
};

}  // namespace daq_studio
