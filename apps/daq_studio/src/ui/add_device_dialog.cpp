#include "ui/add_device_dialog.h"

#include <QApplication>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <exception>

#include "core/daq_session.h"

namespace daq_studio
{

AddDeviceDialog::AddDeviceDialog(DaqSession& session, QWidget* parent)
    : QDialog(parent)
    , session_(session)
{
    setWindowTitle(tr("新增裝置"));
    resize(720, 420);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("可用裝置（模擬裝置與區域網路上探索到的 openDAQ 裝置）：")));

    table_ = new QTableWidget(0, 4, this);
    table_->setHorizontalHeaderLabels({tr("名稱"), tr("連線字串"), tr("型號"), tr("序號")});
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setShowGrid(false);
    table_->verticalHeader()->setVisible(false);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->setSpacing(10);
    layout->addWidget(table_);

    refreshButton_ = new QPushButton(tr("重新掃描"), this);
    layout->addWidget(refreshButton_, 0, Qt::AlignLeft);

    layout->addWidget(new QLabel(tr("連線字串（可手動輸入，例如 daq.nd://192.168.1.10）：")));
    connectionEdit_ = new QLineEdit(QStringLiteral("daqref://device0"), this);
    layout->addWidget(connectionEdit_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("連線"));
    buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    layout->addWidget(buttons);

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(refreshButton_, &QPushButton::clicked, this, &AddDeviceDialog::refresh);
    connect(table_, &QTableWidget::itemSelectionChanged, this, &AddDeviceDialog::onSelectionChanged);
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this] { accept(); });

    // Scan once the dialog is visible.
    QTimer::singleShot(0, this, &AddDeviceDialog::refresh);
}

QString AddDeviceDialog::connectionString() const
{
    return connectionEdit_->text().trimmed();
}

void AddDeviceDialog::refresh()
{
    refreshButton_->setEnabled(false);
    refreshButton_->setText(tr("掃描中…"));
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QApplication::processEvents();

    table_->setRowCount(0);
    try
    {
        // TODO(M1): run discovery on a worker thread so the UI stays responsive.
        const auto devices = session_.availableDevices();
        table_->setRowCount(static_cast<int>(devices.size()));
        for (int row = 0; row < static_cast<int>(devices.size()); ++row)
        {
            const auto& d = devices[row];
            table_->setItem(row, 0, new QTableWidgetItem(d.name));
            table_->setItem(row, 1, new QTableWidgetItem(d.connectionString));
            table_->setItem(row, 2, new QTableWidgetItem(d.model));
            table_->setItem(row, 3, new QTableWidgetItem(d.serialNumber));
        }
        table_->resizeColumnsToContents();
    }
    catch (const std::exception& e)
    {
        table_->setRowCount(1);
        table_->setItem(0, 0, new QTableWidgetItem(tr("掃描失敗：%1").arg(QString::fromLocal8Bit(e.what()))));
    }

    QApplication::restoreOverrideCursor();
    refreshButton_->setText(tr("重新掃描"));
    refreshButton_->setEnabled(true);
}

void AddDeviceDialog::onSelectionChanged()
{
    const auto rows = table_->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    if (auto* item = table_->item(rows.first().row(), 1))
        connectionEdit_->setText(item->text());
}

}  // namespace daq_studio
