#pragma once

#include <QDialog>

class QLineEdit;
class QPushButton;
class QTableWidget;

namespace daq_studio
{

class DaqSession;

// Lists devices found by openDAQ (simulated + LAN discovery) and lets the user
// pick one or type a connection string manually.
class AddDeviceDialog : public QDialog
{
    Q_OBJECT

public:
    AddDeviceDialog(DaqSession& session, QWidget* parent = nullptr);

    QString connectionString() const;

private Q_SLOTS:
    void refresh();
    void onSelectionChanged();

private:
    DaqSession& session_;
    QTableWidget* table_ = nullptr;
    QLineEdit* connectionEdit_ = nullptr;
    QPushButton* refreshButton_ = nullptr;
};

}  // namespace daq_studio
