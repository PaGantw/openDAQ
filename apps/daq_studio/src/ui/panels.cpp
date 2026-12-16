#include "ui/panels.h"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

#include "core/channel_registry.h"
#include "ui/yt_plot_widget.h"

namespace daq_studio
{

namespace
{

QString fmt(double v)
{
    const double a = std::fabs(v);
    if (a != 0 && (a >= 1e6 || a < 1e-3))
        return QString::number(v, 'g', 5);
    return QString::number(v, 'f', a >= 1000 ? 1 : (a >= 100 ? 2 : (a >= 10 ? 3 : 4)));
}

}  // namespace

// ---------------------------------------------------------------- YtPanel

YtPanel::YtPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    auto* body = new QWidget(this);
    auto* layout = new QVBoxLayout(body);
    layout->setContentsMargins(0, 0, 0, 0);

    auto* bar = new QHBoxLayout();
    bar->addWidget(new QLabel(tr("時間範圍"), body));
    windowCombo_ = new QComboBox(body);
    const QList<QPair<QString, double>> windows = {{tr("1 秒"), 1},   {tr("5 秒"), 5},   {tr("10 秒"), 10}, {tr("30 秒"), 30},
                                                    {tr("1 分鐘"), 60}, {tr("2 分鐘"), 120}};
    for (const auto& w : windows)
        windowCombo_->addItem(w.first, w.second);
    windowCombo_->setCurrentIndex(2);
    bar->addWidget(windowCombo_);
    lanes_ = new QCheckBox(tr("分格顯示"), body);
    lanes_->setChecked(true);
    bar->addWidget(lanes_);
    pauseButton_ = new QPushButton(tr("暫停畫面"), body);
    pauseButton_->setCheckable(true);
    bar->addWidget(pauseButton_);
    auto* clearCursors = new QPushButton(tr("清除游標"), body);
    bar->addWidget(clearCursors);
    bar->addStretch(1);
    layout->addLayout(bar);

    plot_ = new YtPlotWidget(body);
    layout->addWidget(plot_, 1);
    info_ = new QLabel(body);
    info_->setTextFormat(Qt::PlainText);
    info_->setStyleSheet(QStringLiteral("color: gray;"));
    info_->setText(tr("左鍵點擊設定游標 A，右鍵設定游標 B；暫停後可拖曳平移、滾輪縮放。"));
    layout->addWidget(info_);
    setBody(body);

    connect(windowCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { plot_->setWindowSeconds(windowCombo_->currentData().toDouble()); });
    connect(lanes_, &QCheckBox::toggled, this,
            [this](bool on) { plot_->setLayoutMode(on ? YtPlotWidget::Layout::Lanes : YtPlotWidget::Layout::Overlay); });
    connect(pauseButton_, &QPushButton::toggled, this,
            [this](bool paused)
            {
                plot_->setLive(!paused);
                pauseButton_->setText(paused ? tr("繼續即時") : tr("暫停畫面"));
            });
    connect(clearCursors, &QPushButton::clicked, plot_, &YtPlotWidget::clearCursors);
    connect(plot_, &YtPlotWidget::cursorsChanged, this, [this] { updateCursorInfo(); });
    plot_->setWindowSeconds(10.0);
}

void YtPanel::syncChannels()
{
    const auto list = channels();
    plot_->setChannels(list);
    dirty_ = false;
}

void YtPanel::refresh()
{
    if (dirty_)
        syncChannels();
    // The channel list can change when channels are enabled in the table while channelIds_ is empty
    if (channelIds().isEmpty())
    {
        const auto list = channels();
        static thread_local size_t lastCount = 0;
        (void)lastCount;
        plot_->setChannels(list);
    }
    plot_->update();
    if (plot_->hasCursorA() || plot_->hasCursorB())
        updateCursorInfo();
}

void YtPanel::updateCursorInfo()
{
    QStringList lines;
    const bool a = plot_->hasCursorA(), b = plot_->hasCursorB();
    if (!a && !b)
    {
        info_->setText(tr("左鍵點擊設定游標 A，右鍵設定游標 B；暫停後可拖曳平移、滾輪縮放。"));
        return;
    }
    QString head;
    if (a)
        head += QStringLiteral("A = %1 s   ").arg(plot_->cursorA(), 0, 'f', 4);
    if (b)
        head += QStringLiteral("B = %1 s   ").arg(plot_->cursorB(), 0, 'f', 4);
    if (a && b)
    {
        const double dt = std::fabs(plot_->cursorB() - plot_->cursorA());
        head += QStringLiteral("ΔT = %1 s").arg(dt, 0, 'f', 4);
        if (dt > 0)
            head += QStringLiteral(" (%1 Hz)").arg(1.0 / dt, 0, 'g', 5);
    }
    lines << head;
    for (const auto& c : channels())
    {
        QString line = QStringLiteral("%1 [%2]:").arg(c->name, c->unit);
        double va = 0, vb = 0;
        const bool okA = a && c->buffer->valueAt(plot_->cursorA(), va);
        const bool okB = b && c->buffer->valueAt(plot_->cursorB(), vb);
        if (okA)
            line += QStringLiteral("  A=%1").arg(fmt(va));
        if (okB)
            line += QStringLiteral("  B=%1").arg(fmt(vb));
        if (okA && okB)
        {
            line += QStringLiteral("  Δ=%1").arg(fmt(vb - va));
            const auto s = c->buffer->stats(std::min(plot_->cursorA(), plot_->cursorB()), std::max(plot_->cursorA(), plot_->cursorB()));
            if (s.count > 0)
                line += QStringLiteral("  最小 %1  最大 %2  平均 %3  RMS %4  峰峰 %5")
                            .arg(fmt(s.min), fmt(s.max), fmt(s.mean), fmt(s.rms), fmt(s.peakToPeak));
        }
        lines << line;
    }
    info_->setText(lines.join(QLatin1Char('\n')));
}

QJsonObject YtPanel::save() const
{
    auto o = DashboardPanel::save();
    o[QStringLiteral("window")] = windowCombo_->currentData().toDouble();
    o[QStringLiteral("lanes")] = lanes_->isChecked();
    return o;
}

void YtPanel::load(const QJsonObject& json)
{
    DashboardPanel::load(json);
    const double w = json[QStringLiteral("window")].toDouble(10.0);
    for (int i = 0; i < windowCombo_->count(); ++i)
        if (windowCombo_->itemData(i).toDouble() == w)
            windowCombo_->setCurrentIndex(i);
    lanes_->setChecked(json[QStringLiteral("lanes")].toBool(true));
}

// ----------------------------------------------------------- NumericPanel

NumericPanel::NumericPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    body_ = new QWidget(this);
    grid_ = new QGridLayout(body_);
    grid_->setContentsMargins(0, 0, 0, 0);
    setBody(body_);
}

void NumericPanel::rebuild()
{
    for (auto& t : tiles_)
    {
        delete t.name;
        delete t.value;
        delete t.detail;
    }
    tiles_.clear();

    const auto list = channels();
    const int columns = list.size() <= 2 ? static_cast<int>(list.size()) : (list.size() <= 4 ? 2 : 3);
    int index = 0;
    for (const auto& c : list)
    {
        Tile t;
        t.channel = c;
        t.name = new QLabel(c->name, body_);
        t.name->setAlignment(Qt::AlignCenter);
        t.name->setStyleSheet(QStringLiteral("color: %1; font-weight: bold;").arg(c->color.name()));
        t.value = new QLabel(QStringLiteral("—"), body_);
        t.value->setAlignment(Qt::AlignCenter);
        QFont f = t.value->font();
        f.setPointSize(26);
        f.setBold(true);
        t.value->setFont(f);
        t.detail = new QLabel(body_);
        t.detail->setAlignment(Qt::AlignCenter);
        t.detail->setStyleSheet(QStringLiteral("color: gray;"));
        const int row = (index / std::max(1, columns)) * 3;
        const int col = index % std::max(1, columns);
        grid_->addWidget(t.name, row, col);
        grid_->addWidget(t.value, row + 1, col);
        grid_->addWidget(t.detail, row + 2, col);
        tiles_.push_back(t);
        ++index;
    }
    dirty_ = false;
}

void NumericPanel::refresh()
{
    const auto list = channels();
    bool same = list.size() == tiles_.size();
    for (size_t i = 0; same && i < list.size(); ++i)
        same = list[i] == tiles_[i].channel;
    if (dirty_ || !same)
        rebuild();

    for (auto& t : tiles_)
    {
        double tl, v;
        if (!t.channel->buffer->latest(tl, v))
        {
            t.value->setText(QStringLiteral("—"));
            continue;
        }
        t.value->setText(fmt(v) + QStringLiteral(" ") + t.channel->unit);
        const auto s = t.channel->buffer->stats(tl - 1.0, tl);
        t.detail->setText(tr("近 1 秒  最小 %1  最大 %2  平均 %3").arg(fmt(s.min), fmt(s.max), fmt(s.mean)));
    }
}

}  // namespace daq_studio
