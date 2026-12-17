#include "ui/alarm_panel.h"

#include <QAbstractTableModel>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QSettings>
#include <QScrollBar>
#include <QTableView>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include "core/alarm_monitor.h"

namespace daq_studio
{

// Newest event first. A model instead of table items: thousands of events must not slow down the window.
class AlarmPanel::Model : public QAbstractTableModel
{
public:
    using QAbstractTableModel::QAbstractTableModel;

    void setEvents(std::vector<AlarmEvent> events)
    {
        beginResetModel();
        events_ = std::move(events);
        endResetModel();
    }
    int rowCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : static_cast<int>(events_.size()); }
    int columnCount(const QModelIndex& parent = {}) const override { return parent.isValid() ? 0 : 6; }
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole)
            return {};
        return QStringList{AlarmPanel::tr("時間"), AlarmPanel::tr("擷取時間 [s]"), AlarmPanel::tr("通道"), AlarmPanel::tr("狀態"), AlarmPanel::tr("數值"), AlarmPanel::tr("限值")}
            .value(section);
    }
    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid() || index.row() >= rowCount())
            return {};
        const auto& e = events_[events_.size() - 1 - static_cast<size_t>(index.row())];
        if (role == Qt::ForegroundRole && index.column() == 3 && !e.cleared)
            return QColor(214, 39, 40);
        if (role != Qt::DisplayRole)
            return {};
        switch (index.column())
        {
            case 0: return e.time.toString(QStringLiteral("HH:mm:ss.zzz"));
            case 1: return QString::number(e.seconds, 'f', 3);
            case 2: return e.channel;
            case 3: return e.cleared ? AlarmPanel::tr("已恢復正常") : (e.high ? AlarmPanel::tr("超過上限") : AlarmPanel::tr("低於下限"));
            case 4: return QStringLiteral("%1 %2").arg(e.value, 0, 'g', 6).arg(e.unit);
            default: return QStringLiteral("%1 %2").arg(e.limit, 0, 'g', 6).arg(e.unit);
        }
    }

private:
    std::vector<AlarmEvent> events_;
};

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

    // Hysteresis and delay keep a signal that hovers around a limit from raising hundreds of events
    QSettings settings;
    auto* options = new QHBoxLayout;
    auto* hysteresis = new QDoubleSpinBox(this);
    hysteresis->setRange(0, 50);
    hysteresis->setDecimals(1);
    hysteresis->setSuffix(QStringLiteral(" %"));
    hysteresis->setValue(settings.value(QStringLiteral("alarm/hysteresis"), 0.0).toDouble());
    hysteresis->setToolTip(tr("警報解除前，數值要回到界限內多少（上下限間距的百分比）"));
    auto* delay = new QDoubleSpinBox(this);
    delay->setRange(0, 3600);
    delay->setDecimals(2);
    delay->setSuffix(tr(" 秒"));
    delay->setValue(settings.value(QStringLiteral("alarm/delay"), 0.0).toDouble());
    delay->setToolTip(tr("數值要連續超限多久才算警報"));
    monitor_.setHysteresisPercent(hysteresis->value());
    monitor_.setDelaySeconds(delay->value());
    options->addWidget(new QLabel(tr("遲滯"), this));
    options->addWidget(hysteresis);
    options->addWidget(new QLabel(tr("延遲"), this));
    options->addWidget(delay);
    options->addStretch(1);
    layout->addLayout(options);
    connect(hysteresis, &QDoubleSpinBox::valueChanged, this,
            [this](double v)
            {
                monitor_.setHysteresisPercent(v);
                QSettings().setValue(QStringLiteral("alarm/hysteresis"), v);
            });
    connect(delay, &QDoubleSpinBox::valueChanged, this,
            [this](double v)
            {
                monitor_.setDelaySeconds(v);
                QSettings().setValue(QStringLiteral("alarm/delay"), v);
            });

    model_ = new Model(this);
    table_ = new QTableView(this);
    table_->setModel(model_);
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table_, 1);

    // Fast signals can raise many alarms per second: update the table at most 4 times per second
    timer_ = new QTimer(this);
    timer_->setInterval(250);
    connect(timer_, &QTimer::timeout, this, &AlarmPanel::updateSummary);
    timer_->start();
    connect(&monitor_, &AlarmMonitor::alarmChanged, this, [this] { changed_ = true; });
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
    changed_ = false;
    const int position = table_->verticalScrollBar()->value();
    model_->setEvents(monitor_.events());
    table_->verticalScrollBar()->setValue(position);
    updateSummary();
}

void AlarmPanel::updateSummary()
{
    if (changed_)
    {
        rebuild();
        return;
    }
    const int active = monitor_.activeCount();
    summary_->setText(active > 0 ? tr("目前超限：%1").arg(monitor_.activeChannels().join(QStringLiteral("、"))) : tr("目前沒有超限的通道（在通道表勾選「檢查上下限」並設定上下限）"));
}

}  // namespace daq_studio
