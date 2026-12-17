#include "ui/alarm_panel.h"

#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTextStream>
#include <QVBoxLayout>

#include "core/alarm_monitor.h"

namespace daq_studio
{

AlarmPanel::AlarmPanel(AlarmMonitor& monitor, QWidget* parent)
    : QWidget(parent)
    , monitor_(monitor)
{
    auto* layout = new QVBoxLayout(this);
    auto* bar = new QHBoxLayout;
    summary_ = new QLabel(this);
    auto* clear = new QPushButton(tr("清除紀錄"), this);
    auto* exportButton = new QPushButton(tr("匯出 CSV…"), this);
    bar->addWidget(summary_, 1);
    bar->addWidget(exportButton);
    bar->addWidget(clear);
    layout->addLayout(bar);

    table_ = new QTableWidget(0, 6, this);
    table_->setHorizontalHeaderLabels({tr("時間"), tr("擷取時間 [s]"), tr("通道"), tr("狀態"), tr("數值"), tr("限值")});
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table_, 1);

    connect(&monitor_, &AlarmMonitor::alarmChanged, this, &AlarmPanel::rebuild);
    connect(clear, &QPushButton::clicked, this,
            [this]
            {
                monitor_.clearEvents();
                rebuild();
            });
    connect(exportButton, &QPushButton::clicked, this,
            [this]
            {
                const QString path = QFileDialog::getSaveFileName(this, tr("匯出警報紀錄"), QStringLiteral("alarms.csv"), tr("CSV (*.csv)"));
                if (path.isEmpty())
                    return;
                QFile file(path);
                if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
                    return;
                QTextStream out(&file);
                out << "time,acquisition time [s],channel,state,value,limit\n";
                for (const auto& e : monitor_.events())
                    out << e.time.toString(Qt::ISODateWithMs) << ',' << e.seconds << ",\"" << e.channel << "\","
                        << (e.cleared ? "cleared" : (e.high ? "high" : "low")) << ',' << e.value << ',' << e.limit << '\n';
            });
    rebuild();
}

void AlarmPanel::rebuild()
{
    const auto events = monitor_.events();
    table_->setRowCount(static_cast<int>(events.size()));
    // newest first
    for (int row = 0; row < static_cast<int>(events.size()); ++row)
    {
        const auto& e = events[events.size() - 1 - static_cast<size_t>(row)];
        const QString state = e.cleared ? tr("已恢復正常") : (e.high ? tr("超過上限") : tr("低於下限"));
        const QStringList cells{e.time.toString(QStringLiteral("HH:mm:ss.zzz")),
                                QString::number(e.seconds, 'f', 3),
                                e.channel,
                                state,
                                QStringLiteral("%1 %2").arg(e.value, 0, 'g', 6).arg(e.unit),
                                QStringLiteral("%1 %2").arg(e.limit, 0, 'g', 6).arg(e.unit)};
        for (int c = 0; c < cells.size(); ++c)
        {
            auto* item = new QTableWidgetItem(cells[c]);
            if (!e.cleared && c == 3)
                item->setForeground(QColor(214, 39, 40));
            table_->setItem(row, c, item);
        }
    }
    const int active = monitor_.activeCount();
    summary_->setText(active > 0 ? tr("目前超限：%1").arg(monitor_.activeChannels().join(QStringLiteral("、"))) : tr("目前沒有超限的通道（在通道表勾選「檢查上下限」並設定上下限）"));
}

}  // namespace daq_studio
