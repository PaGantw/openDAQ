#include "ui/playback_page.h"

#include <QCheckBox>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "core/file_reader.h"
#include "ui/yt_plot_widget.h"

namespace daq_studio
{

namespace
{

QString num(double v)
{
    const double a = std::fabs(v);
    if (a != 0 && (a >= 1e6 || a < 1e-3))
        return QString::number(v, 'g', 5);
    return QString::number(v, 'f', a >= 1000 ? 1 : (a >= 100 ? 2 : (a >= 10 ? 3 : 4)));
}

const QColor kColors[] = {QColor(31, 119, 224), QColor(240, 130, 30), QColor(44, 160, 44), QColor(214, 39, 40),
                          QColor(148, 103, 189), QColor(140, 86, 75), QColor(227, 119, 194), QColor(23, 190, 207)};

}  // namespace

PlaybackPage::PlaybackPage(QWidget* parent)
    : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    auto* bar = new QHBoxLayout;
    info_ = new QLabel(this);
    auto* lanes = new QCheckBox(tr("分格顯示"), this);
    lanes->setChecked(true);
    auto* fitButton = new QPushButton(tr("顯示全部"), this);
    auto* clear = new QPushButton(tr("清除游標"), this);
    auto* exportButton = new QPushButton(tr("匯出區段 CSV…"), this);
    bar->addWidget(info_, 1);
    bar->addWidget(lanes);
    bar->addWidget(fitButton);
    bar->addWidget(clear);
    bar->addWidget(exportButton);
    layout->addLayout(bar);

    plot_ = new YtPlotWidget(this);
    plot_->setLive(false);
    layout->addWidget(plot_, 3);

    segment_ = new QLabel(this);
    layout->addWidget(segment_);

    table_ = new QTableWidget(0, 10, this);
    table_->setHorizontalHeaderLabels(
        {tr("通道"), tr("單位"), tr("游標 A"), tr("游標 B"), tr("B − A"), tr("最小"), tr("最大"), tr("平均"), tr("RMS"), tr("峰峰值")});
    table_->verticalHeader()->setVisible(false);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::NoSelection);
    table_->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(table_, 2);

    connect(lanes, &QCheckBox::toggled, this, [this](bool on) { plot_->setLayoutMode(on ? YtPlotWidget::Layout::Lanes : YtPlotWidget::Layout::Overlay); });
    connect(fitButton, &QPushButton::clicked, this, &PlaybackPage::fit);
    connect(clear, &QPushButton::clicked, plot_, &YtPlotWidget::clearCursors);
    connect(exportButton, &QPushButton::clicked, this, &PlaybackPage::exportSegment);
    connect(plot_, &YtPlotWidget::cursorsChanged, this, &PlaybackPage::updateTable);
    connect(plot_, &YtPlotWidget::viewChanged, this, &PlaybackPage::updateTable);
}

QString PlaybackPage::title() const
{
    return tr("回放：%1").arg(QFileInfo(path_).fileName());
}

QString PlaybackPage::load(const QString& path)
{
    std::vector<LoadedChannel> loaded;
    const QString error = readRecording(path, loaded);
    if (!error.isEmpty())
        return error;
    path_ = path;
    channels_.clear();
    double tEnd = 0.0;
    size_t samples = 0;
    for (size_t i = 0; i < loaded.size(); ++i)
    {
        auto c = std::make_shared<Channel>();
        c->id = QStringLiteral("file:%1").arg(i);
        c->name = loaded[i].name;
        c->unit = loaded[i].unit;
        c->sampleRate = loaded[i].sampleRate;
        c->color = kColors[i % (sizeof(kColors) / sizeof(kColors[0]))];
        c->enabled = true;
        c->buffer->setCapacity(std::max<size_t>(loaded[i].t.size() + 1, 16));
        c->buffer->append(loaded[i].t.data(), loaded[i].v.data(), loaded[i].t.size());
        if (!loaded[i].t.empty())
            tEnd = std::max(tEnd, loaded[i].t.back());
        samples = std::max(samples, loaded[i].t.size());
        channels_.push_back(c);
    }
    plot_->setChannels(channels_);
    plot_->clearCursors();
    plot_->fitToData();
    info_->setText(tr("%1 ｜ %2 個通道，%3 筆，長度 %4 秒")
                       .arg(QFileInfo(path).fileName())
                       .arg(channels_.size())
                       .arg(samples)
                       .arg(tEnd, 0, 'f', 3));
    updateTable();
    return {};
}

void PlaybackPage::fit()
{
    plot_->fitToData();
    updateTable();
}

std::vector<PlaybackPage::Row> PlaybackPage::rows() const
{
    std::vector<Row> result;
    const bool a = plot_->hasCursorA(), b = plot_->hasCursorB();
    double from = plot_->viewStart(), to = plot_->viewEnd();
    if (a && b)
    {
        from = std::min(plot_->cursorA(), plot_->cursorB());
        to = std::max(plot_->cursorA(), plot_->cursorB());
    }
    for (const auto& c : channels_)
    {
        Row r;
        r.name = c->name;
        r.unit = c->unit;
        r.hasA = a && c->buffer->valueAt(plot_->cursorA(), r.a);
        r.hasB = b && c->buffer->valueAt(plot_->cursorB(), r.b);
        const auto s = c->buffer->stats(from, to);
        r.count = s.count;
        r.min = s.min;
        r.max = s.max;
        r.mean = s.mean;
        r.rms = s.rms;
        r.pp = s.peakToPeak;
        result.push_back(r);
    }
    return result;
}

void PlaybackPage::updateTable()
{
    const auto data = rows();
    const bool a = plot_->hasCursorA(), b = plot_->hasCursorB();
    if (a && b)
    {
        const double lo = std::min(plot_->cursorA(), plot_->cursorB());
        const double hi = std::max(plot_->cursorA(), plot_->cursorB());
        segment_->setText(tr("統計範圍：游標 A–B，%1 s 到 %2 s（長度 %3 s）").arg(lo, 0, 'f', 4).arg(hi, 0, 'f', 4).arg(hi - lo, 0, 'f', 4));
    }
    else
        segment_->setText(tr("統計範圍：目前畫面（左鍵點一下放游標 A，Shift＋左鍵放游標 B，就能算兩個游標之間的區段）"));

    table_->setRowCount(static_cast<int>(data.size()));
    for (int i = 0; i < static_cast<int>(data.size()); ++i)
    {
        const auto& r = data[static_cast<size_t>(i)];
        const QStringList cells{r.name,
                                r.unit,
                                r.hasA ? num(r.a) : QStringLiteral("—"),
                                r.hasB ? num(r.b) : QStringLiteral("—"),
                                r.hasA && r.hasB ? num(r.b - r.a) : QStringLiteral("—"),
                                r.count ? num(r.min) : QStringLiteral("—"),
                                r.count ? num(r.max) : QStringLiteral("—"),
                                r.count ? num(r.mean) : QStringLiteral("—"),
                                r.count ? num(r.rms) : QStringLiteral("—"),
                                r.count ? num(r.pp) : QStringLiteral("—")};
        for (int c = 0; c < cells.size(); ++c)
        {
            auto* item = new QTableWidgetItem(cells[c]);
            if (c >= 2)
                item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            if (c == 0)
                item->setForeground(channels_[static_cast<size_t>(i)]->color);
            table_->setItem(i, c, item);
        }
    }
}

void PlaybackPage::exportSegment()
{
    if (channels_.empty())
        return;
    double from = plot_->viewStart(), to = plot_->viewEnd();
    if (plot_->hasCursorA() && plot_->hasCursorB())
    {
        from = std::min(plot_->cursorA(), plot_->cursorB());
        to = std::max(plot_->cursorA(), plot_->cursorB());
    }
    const QString target = QFileDialog::getSaveFileName(
        this, tr("匯出區段"), QFileInfo(path_).absolutePath() + QStringLiteral("/segment.csv"), tr("CSV (*.csv)"));
    if (target.isEmpty())
        return;
    QFile out(target);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text))
        return;
    QStringList header{QStringLiteral("time [s]")};
    std::vector<std::vector<double>> times(channels_.size()), values(channels_.size());
    size_t rows = SIZE_MAX;
    for (size_t i = 0; i < channels_.size(); ++i)
    {
        header << (channels_[i]->unit.isEmpty() ? channels_[i]->name : QStringLiteral("%1 [%2]").arg(channels_[i]->name, channels_[i]->unit));
        channels_[i]->buffer->copyRange(from, to, times[i], values[i]);
        rows = std::min(rows, times[i].size());
    }
    out.write(header.join(QLatin1Char(',')).toUtf8() + "\n");
    for (size_t r = 0; r < rows; ++r)
    {
        QString line = QString::number(times[0][r], 'g', 10);
        for (size_t i = 0; i < channels_.size(); ++i)
            line += QLatin1Char(',') + QString::number(values[i][r], 'g', 9);
        out.write(line.toUtf8() + "\n");
    }
}

}  // namespace daq_studio
