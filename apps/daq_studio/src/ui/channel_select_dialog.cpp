#include "ui/channel_select_dialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QLabel>
#include <QListWidget>
#include <QVBoxLayout>

#include "core/channel_registry.h"

namespace daq_studio
{

ChannelSelectDialog::ChannelSelectDialog(ChannelRegistry& registry, const QStringList& selected, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("選擇通道"));
    auto* layout = new QVBoxLayout(this);
    all_ = new QCheckBox(tr("顯示所有已啟用的通道（自動跟隨通道總表）"), this);
    all_->setChecked(selected.isEmpty());
    layout->addWidget(all_);

    list_ = new QListWidget(this);
    for (const auto& c : registry.channels())
    {
        auto* item = new QListWidgetItem(QStringLiteral("%1  [%2]").arg(c->name, c->deviceName.isEmpty() ? tr("數學通道") : c->deviceName), list_);
        item->setData(Qt::UserRole, c->id);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(selected.contains(c->id) ? Qt::Checked : Qt::Unchecked);
    }
    list_->setEnabled(!all_->isChecked());
    layout->addWidget(list_);
    connect(all_, &QCheckBox::toggled, list_, [this](bool on) { list_->setEnabled(!on); });

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    resize(420, 420);
}

QStringList ChannelSelectDialog::selectedIds() const
{
    QStringList ids;
    if (all_->isChecked())
        return ids;
    for (int i = 0; i < list_->count(); ++i)
        if (list_->item(i)->checkState() == Qt::Checked)
            ids << list_->item(i)->data(Qt::UserRole).toString();
    return ids;
}

}  // namespace daq_studio
