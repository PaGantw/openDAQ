#pragma once

#include <QMainWindow>

#include <memory>

class QLabel;
class QPlainTextEdit;
class QTableWidget;
class QTreeWidget;
class QTreeWidgetItem;

namespace daq_studio
{

class DaqSession;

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

private Q_SLOTS:
    void addDevice();
    void addSimulatedDevice();
    void removeSelectedDevice();
    void removeAllDevices();
    void refreshTree();
    void showSelectedProperties();
    void showAbout();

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
};

}  // namespace daq_studio
