#include "ui/channel_table_widget.h"

#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "core/channel_registry.h"
#include "ui/theme.h"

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

// [learn:tare]
// Uses the mean of the last half second as the new zero point
void tare(Channel& channel)
{
    double t, v;
    if (!channel.buffer->latest(t, v))
        return;
    const auto s = channel.buffer->stats(t - 0.5, t);
    if (s.count > 0)
        channel.tare = channel.tare.load() + s.mean;
}
// [/learn:tare]

QIcon colorIcon(const QColor& color)
{
    QPixmap pixmap(48, 48);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(6, 6, 36, 36);
    return QIcon(pixmap);
}

}  // namespace

ChannelTableWidget::ChannelTableWidget(ChannelRegistry& registry, QWidget* parent)
    : QWidget(parent)
    , registry_(registry)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(8, 8, 8, 0);

    auto* bar = new QHBoxLayout();
    auto* showAll = new QPushButton(tr("全部顯示"), this);
    auto* hideAll = new QPushButton(tr("全部隱藏"), this);
    auto* tareAll = new QPushButton(tr("全部歸零"), this);
    auto* clearTare = new QPushButton(tr("清除歸零"), this);
    bar->addWidget(showAll);
    bar->addWidget(hideAll);
    bar->addWidget(tareAll);
    bar->addWidget(clearTare);
    bar->addStretch(1);
    layout->addLayout(bar);

    table_ = new QTableWidget(0, ColCount, this);
    table_->setHorizontalHeaderLabels({tr("顯示"), tr("名稱"), tr("裝置"), tr("單位"), tr("取樣率"), tr("縮放 a"), tr("偏移 b"), tr("目前值"), tr("歸零"),
                                       tr("檢查上下限"), tr("下限"), tr("上限"), tr("缺漏")});
    table_->verticalHeader()->setVisible(false);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    table_->setShowGrid(false);
    table_->verticalHeader()->setDefaultSectionSize(32);
    table_->setIconSize({14, 14});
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
                    if (c->enabled)
                        tare(*c);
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

        auto* name = makeItem(ColName, c->name, true);
        name->setIcon(colorIcon(c->color));
        name->setToolTip(tr("點兩下可以改名稱；右鍵可以改顏色"));
        makeItem(ColDevice, c->isMath ? tr("數學通道") : QStringLiteral("%1 / %2").arg(c->deviceName, c->groupName), false);
        makeItem(ColUnit, c->unit, true)->setToolTip(tr("點兩下可以改單位；清空後會恢復裝置回報的單位"));
        makeItem(ColRate, rateText(c->sampleRate), false);
        makeItem(ColScaleA, QString::number(c->scaleA.load(), 'g', 10), true);
        makeItem(ColScaleB, QString::number(c->scaleB.load(), 'g', 10), true);
        makeItem(ColValue, QStringLiteral("—"), false);

        auto* tareButton = new QPushButton(tr("歸零"), table_);
        connect(tareButton, &QPushButton::clicked, this,
                [c] { tare(*c); });
        tareButton->setProperty("compact", true);
        table_->setCellWidget(row, ColTare, tareButton);

        auto* alarm = makeItem(ColAlarm, {}, false);
        alarm->setFlags(alarm->flags() | Qt::ItemIsUserCheckable);
        alarm->setCheckState(c->alarmEnabled ? Qt::Checked : Qt::Unchecked);
        makeItem(ColLow, QString::number(c->alarmLow.load(), 'g', 8), true);
        makeItem(ColHigh, QString::number(c->alarmHigh.load(), 'g', 8), true);
        makeItem(ColGaps, {}, false);
    }
    table_->resizeColumnsToContents();
    table_->setColumnWidth(ColName, std::max(150, table_->columnWidth(ColName)));
    table_->setColumnWidth(ColValue, 140);
    updating_ = false;
    refreshValues();
}

void ChannelTableWidget::refreshValues()
{
    const auto& channels = registry_.channels();
    if (table_->rowCount() != static_cast<int>(channels.size()))
        return;
    updating_ = true;
    for (int row = 0; row < static_cast<int>(channels.size()); ++row)
    {
        double t, v;
        if (auto* item = table_->item(row, ColValue))
            item->setText(channels[row]->buffer->latest(t, v) ? QStringLiteral("%1 %2").arg(fmt(v), channels[row]->unit) : QStringLiteral("—"));
        if (auto* item = table_->item(row, ColGaps))
        {
            const auto gaps = channels[row]->gapCount.load();
            item->setText(gaps == 0 ? QStringLiteral("—") : tr("%1 次，%2 筆").arg(gaps).arg(channels[row]->lostSamples.load()));
            item->setForeground(gaps == 0 ? Theme::colors().textMuted : Theme::colors().warning);
        }
    }
    updating_ = false;
}

ChannelTableWidget::Hit ChannelTableWidget::hit(const QPoint& pos) const
{
    const QPoint inTable = table_->viewport()->mapFrom(this, pos);
    Hit result;
    const int row = table_->rowAt(inTable.y());
    if (table_->viewport()->rect().contains(inTable) && row >= 0 && row < static_cast<int>(registry_.channels().size()))
        result.channel = registry_.channels()[row];
    switch (table_->rect().contains(table_->mapFrom(this, pos)) ? table_->columnAt(inTable.x()) : -1)
    {
        case ColDevice: result.topic = QStringLiteral("device-tree"); break;
        case ColRate: result.topic = QStringLiteral("acquisition"); break;
        case ColValue: result.topic = QStringLiteral("numeric"); break;
        case ColGaps: result.topic = QStringLiteral("data-gaps"); break;
        default: result.topic = QStringLiteral("channel-table"); break;
    }
    return result;
}

void ChannelTableWidget::fillMenu(QMenu& menu, const QPoint& pos)
{
    const auto channel = hit(pos).channel;
    if (!channel || !isEnabled())  // without the right to change channels the table is disabled, but has a menu with the help
        return;
    menu.addAction(tr("歸零"), this, [channel] { tare(*channel); });
    menu.addAction(tr("清除歸零"), this, [channel] { channel->tare = 0.0; })->setEnabled(channel->tare != 0.0);
    menu.addAction(tr("改變顏色…"), this, [this, channel] { chooseColor(channel); });
    menu.addAction(tr("兩點校正…"), this, [this, channel] { twoPointCalibration(channel); });
    menu.addAction(tr("縮放還原為 1，偏移還原為 0"), this,
                   [this, channel]
                   {
                       channel->scaleA = 1.0;
                       channel->scaleB = 0.0;
                       registry_.notifySettingsChanged();
                       rebuild();
                   });
}

// Two points "now shows X, should show Y" give a new line. It is combined with the current scaling and tare, so the
// channel shows the real values afterwards and the tare is cleared.
void ChannelTableWidget::twoPointCalibration(const ChannelPtr& channel)
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("兩點校正：%1").arg(channel->name));
    auto* form = new QFormLayout(&dlg);
    form->addRow(new QLabel(tr("輸入兩組「目前顯示的值」和「實際應該是多少」。\n可以先在第一個標準點按「取目前值」，換到第二個標準點再按一次。"), &dlg));
    auto spin = [&dlg]
    {
        auto* s = new QDoubleSpinBox(&dlg);
        s->setRange(-1e12, 1e12);
        s->setDecimals(6);
        return s;
    };
    QDoubleSpinBox* shown[2] = {spin(), spin()};
    QDoubleSpinBox* real[2] = {spin(), spin()};
    for (int i = 0; i < 2; ++i)
    {
        auto* row = new QHBoxLayout;
        auto* grab = new QPushButton(tr("取目前值"), &dlg);
        QObject::connect(grab, &QPushButton::clicked, &dlg,
                         [channel, box = shown[i]]
                         {
                             double t, v;
                             if (!channel->buffer->latest(t, v))
                                 return;
                             const auto s = channel->buffer->stats(t - 0.5, t);
                             box->setValue(s.count > 0 ? s.mean : v);
                         });
        row->addWidget(shown[i], 1);
        row->addWidget(grab);
        form->addRow(tr("第 %1 點：目前顯示").arg(i + 1), row);
        form->addRow(tr("第 %1 點：實際值").arg(i + 1), real[i]);
    }
    auto* error = new QLabel(&dlg);
    error->setStyleSheet(QStringLiteral("color:#d32f2f"));
    form->addRow(error);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("套用"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    form->addRow(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                     [&]
                     {
                         if (std::fabs(shown[1]->value() - shown[0]->value()) < 1e-12)
                             error->setText(tr("兩個「目前顯示」的值不能相同"));
                         else
                             dlg.accept();
                     });
    if (dlg.exec() != QDialog::Accepted)
        return;
    const double a = (real[1]->value() - real[0]->value()) / (shown[1]->value() - shown[0]->value());
    const double b = real[0]->value() - a * shown[0]->value();
    const double oldB = channel->scaleB.load() - channel->tare.load();
    channel->scaleA = a * channel->scaleA.load();
    channel->scaleB = a * oldB + b;
    channel->tare = 0.0;
    registry_.notifySettingsChanged();
    rebuild();
}

void ChannelTableWidget::chooseColor(const ChannelPtr& channel)
{
    const QColor color = QColorDialog::getColor(channel->color, this, tr("選擇 %1 的顏色").arg(channel->name));
    if (!color.isValid())
        return;
    registry_.setColor(channel, color);
    rebuild();
}

void ChannelTableWidget::onItemChanged(QTableWidgetItem* item)
{
    if (updating_)
        return;
    const auto channel = registry_.find(item->data(Qt::UserRole).toString());
    if (!channel)
        return;
    const QString text = item->text().trimmed();
    // Changes the number when the text is valid, otherwise shows the old number again
    const auto setNumber = [&](std::atomic<double>& target)
    {
        bool ok = false;
        const double value = text.toDouble(&ok);
        if (ok && std::isfinite(value))
            target = value;
        else
        {
            updating_ = true;
            item->setText(QString::number(target.load(), 'g', 10));
            updating_ = false;
        }
    };
    const auto showText = [&](const QString& value)
    {
        updating_ = true;
        item->setText(value);
        updating_ = false;
    };
    switch (item->column())
    {
        case ColShow:
            // Rebuilds the table, which deletes this item: do it after the event is finished
            QTimer::singleShot(0, this, [this, channel, on = item->checkState() == Qt::Checked] { registry_.setEnabled(channel, on); });
            return;
        case ColName:
            if (!text.isEmpty())
                registry_.rename(channel, text);
            showText(channel->name);
            return;
        case ColUnit:
            registry_.setUnit(channel, text.isEmpty() ? channel->deviceUnit : text);
            showText(channel->unit);
            return;
        case ColScaleA:
            setNumber(channel->scaleA);
            break;
        case ColScaleB:
            setNumber(channel->scaleB);
            break;
        case ColAlarm:
            channel->alarmEnabled = item->checkState() == Qt::Checked;
            break;
        case ColLow:
            setNumber(channel->alarmLow);
            break;
        case ColHigh:
            setNumber(channel->alarmHigh);
            break;
        default:
            return;
    }
    registry_.notifySettingsChanged();
}

}  // namespace daq_studio
