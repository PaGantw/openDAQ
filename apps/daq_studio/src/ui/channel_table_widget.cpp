#include "ui/channel_table_widget.h"

#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

#include "core/channel_registry.h"

namespace daq_studio
{

namespace
{

QString fmt(double v)
{
    const double a = std::fabs(v);
    if (a != 0 && (a >= 1e6 || a < 1e-3))
        return QString::number(v, 'g', 5);
    return QString::number(v, 'f', a >= 100 ? 2 : 4);
}

QString rateText(double hz)
{
    if (hz <= 0)
        return QStringLiteral("—");
    if (hz >= 1e6)
        return QStringLiteral("%1 MS/s").arg(hz / 1e6, 0, 'g', 4);
    if (hz >= 1e3)
        return QStringLiteral("%1 kS/s").arg(hz / 1e3, 0, 'g', 4);
    return QStringLiteral("%1 S/s").arg(hz, 0, 'g', 4);
}

}  // namespace

ChannelTableWidget::ChannelTableWidget(ChannelRegistry& registry, QWidget* parent)
    : QWidget(parent)
    , registry_(registry)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(2, 2, 2, 2);

    auto* bar = new QHBoxLayout();
    auto* showAll = new QPushButton(tr("全部顯示"), this);
    auto* hideAll = new QPushButton(tr("全部隱藏"), this);
    auto* tareAll = new QPushButton(tr("全部歸零 (Tare)"), this);
    auto* clearTare = new QPushButton(tr("清除歸零"), this);
    bar->addWidget(showAll);
    bar->addWidget(hideAll);
    bar->addWidget(tareAll);
    bar->addWidget(clearTare);
    bar->addStretch(1);
    layout->addLayout(bar);

    table_ = new QTableWidget(0, ColCount, this);
    table_->setHorizontalHeaderLabels({tr("顯示"), tr("名稱"), tr("裝置"), tr("單位"), tr("取樣率"), tr("縮放 a"), tr("偏移 b"), tr("目前值"), tr("歸零"),
                                       tr("警報"), tr("下限"), tr("上限")});
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    layout->addWidget(table_, 1);

    connect(table_, &QTableWidget::itemChanged, this, &ChannelTableWidget::onItemChanged);
    connect(&registry_, &ChannelRegistry::channelsChanged, this, &ChannelTableWidget::rebuild);
    connect(showAll, &QPushButton::clicked, this,
            [this]
            {
                for (const auto& c : registry_.channels())
                    c->enabled = true;
                registry_.notifyChanged();
            });
    connect(hideAll, &QPushButton::clicked, this,
            [this]
            {
                for (const auto& c : registry_.channels())
                    c->enabled = false;
                registry_.notifyChanged();
            });
    connect(tareAll, &QPushButton::clicked, this,
            [this]
            {
                for (const auto& c : registry_.channels())
                {
                    double t, v;
                    if (c->enabled && c->buffer->latest(t, v))
                    {
                        const auto s = c->buffer->stats(t - 0.5, t);
                        if (s.count > 0)
                            c->tare = c->tare.load() + s.mean;
                    }
                }
            });
    connect(clearTare, &QPushButton::clicked, this,
            [this]
            {
                for (const auto& c : registry_.channels())
                    c->tare = 0.0;
            });

    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &ChannelTableWidget::refreshValues);
    timer_->start(250);
    rebuild();
}

void ChannelTableWidget::rebuild()
{
    updating_ = true;
    const auto& channels = registry_.channels();
    table_->setRowCount(static_cast<int>(channels.size()));
    for (int row = 0; row < static_cast<int>(channels.size()); ++row)
    {
        const auto& c = channels[row];
        auto makeItem = [&](Column col, const QString& text, bool editable)
        {
            auto* item = new QTableWidgetItem(text);
            Qt::ItemFlags flags = Qt::ItemIsSelectable | Qt::ItemIsEnabled;
            if (editable)
                flags |= Qt::ItemIsEditable;
            item->setFlags(flags);
            item->setData(Qt::UserRole, c->id);
            table_->setItem(row, col, item);
            return item;
        };

        auto* show = makeItem(ColShow, {}, false);
        show->setFlags(show->flags() | Qt::ItemIsUserCheckable);
        show->setCheckState(c->enabled ? Qt::Checked : Qt::Unchecked);
        show->setBackground(c->color.lighter(170));

        makeItem(ColName, c->name, true);
        makeItem(ColDevice, c->isMath ? tr("數學通道") : QStringLiteral("%1 / %2").arg(c->deviceName, c->groupName), false);
        makeItem(ColUnit, c->unit, c->isMath);
        makeItem(ColRate, rateText(c->sampleRate), false);
        makeItem(ColScaleA, QString::number(c->scaleA.load(), 'g', 10), true);
        makeItem(ColScaleB, QString::number(c->scaleB.load(), 'g', 10), true);
        makeItem(ColValue, QStringLiteral("—"), false);

        auto* tareButton = new QPushButton(tr("歸零"), table_);
        connect(tareButton, &QPushButton::clicked, this,
                [c]
                {
                    double t, v;
                    if (c->buffer->latest(t, v))
                    {
                        const auto s = c->buffer->stats(t - 0.5, t);
                        if (s.count > 0)
                            c->tare = c->tare.load() + s.mean;
                    }
                });
        table_->setCellWidget(row, ColTare, tareButton);

        auto* alarm = makeItem(ColAlarm, {}, false);
        alarm->setFlags(alarm->flags() | Qt::ItemIsUserCheckable);
        alarm->setCheckState(c->alarmEnabled ? Qt::Checked : Qt::Unchecked);
        makeItem(ColLow, QString::number(c->alarmLow.load(), 'g', 8), true);
        makeItem(ColHigh, QString::number(c->alarmHigh.load(), 'g', 8), true);
    }
    table_->resizeColumnsToContents();
    updating_ = false;
}

void ChannelTableWidget::refreshValues()
{
    const auto& channels = registry_.channels();
    if (table_->rowCount() != static_cast<int>(channels.size()) || table_->state() == QAbstractItemView::EditingState)
        return;
    updating_ = true;
    for (int row = 0; row < static_cast<int>(channels.size()); ++row)
    {
        double t, v;
        if (auto* item = table_->item(row, ColValue))
            item->setText(channels[row]->buffer->latest(t, v) ? QStringLiteral("%1 %2").arg(fmt(v), channels[row]->unit) : QStringLiteral("—"));
    }
    updating_ = false;
}

void ChannelTableWidget::onItemChanged(QTableWidgetItem* item)
{
    if (updating_)
        return;
    const auto channel = registry_.find(item->data(Qt::UserRole).toString());
    if (!channel)
        return;
    bool ok = true;
    switch (item->column())
    {
        case ColShow:
            registry_.setEnabled(channel, item->checkState() == Qt::Checked);
            break;
        case ColName:
            channel->name = item->text();
            break;
        case ColUnit:
            channel->unit = item->text();
            break;
        case ColScaleA:
        {
            const double v = item->text().toDouble(&ok);
            if (ok)
                channel->scaleA = v;
            break;
        }
        case ColScaleB:
        {
            const double v = item->text().toDouble(&ok);
            if (ok)
                channel->scaleB = v;
            break;
        }
        case ColAlarm:
            channel->alarmEnabled = item->checkState() == Qt::Checked;
            break;
        case ColLow:
        {
            const double v = item->text().toDouble(&ok);
            if (ok)
                channel->alarmLow = v;
            break;
        }
        case ColHigh:
        {
            const double v = item->text().toDouble(&ok);
            if (ok)
                channel->alarmHigh = v;
            break;
        }
        default:
            break;
    }
    if (!ok)
    {
        updating_ = true;
        item->setText(item->column() == ColScaleA ? QString::number(channel->scaleA.load()) : QString::number(channel->scaleB.load()));
        updating_ = false;
    }
}

}  // namespace daq_studio
