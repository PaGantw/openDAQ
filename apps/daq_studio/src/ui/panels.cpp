#include "ui/panels.h"
#include <QObject>

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "core/channel_registry.h"
#include "ui/theme.h"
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

QString cursorHint()
{
    return QObject::tr("點一下放游標 A，Shift＋點一下放游標 B。滾輪改時間範圍，暫停後可以拖曳。右鍵有更多功能。");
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
    pauseButton_->setToolTip(tr("暫停只停止畫面更新，資料仍會繼續擷取"));
    bar->addWidget(pauseButton_);
    auto* clearCursors = new QPushButton(tr("清除游標"), body);
    bar->addWidget(clearCursors);
    bar->addStretch(1);
    layout->addLayout(bar);

    plot_ = new YtPlotWidget(body);
    layout->addWidget(plot_, 1);
    info_ = new QLabel(body);
    info_->setTextFormat(Qt::PlainText);
    info_->setProperty("muted", true);
    info_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);  // may be cut off, must not widen the panel
    info_->setText(cursorHint());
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

ChannelPtr YtPanel::channelAt(const QPoint& pos) const
{
    return plot_->channelAt(plot_->mapFrom(this, pos));
}

void YtPanel::fillMenu(QMenu& menu, const QPoint& pos)
{
    const double x = plot_->mapFrom(this, pos).x();
    menu.addAction(tr("在這裡放游標 A"), this, [this, x] { plot_->placeCursor(false, x); });
    menu.addAction(tr("在這裡放游標 B"), this, [this, x] { plot_->placeCursor(true, x); });
    menu.addAction(tr("清除游標"), plot_, &YtPlotWidget::clearCursors)->setEnabled(plot_->hasCursorA() || plot_->hasCursorB());
    menu.addSeparator();
    menu.addAction(pauseButton_->isChecked() ? tr("繼續即時顯示") : tr("暫停畫面"), pauseButton_, &QPushButton::toggle);
    menu.addAction(tr("顯示全部資料"), this,
                   [this]
                   {
                       pauseButton_->setChecked(true);
                       plot_->fitToData();
                   });
    menu.addSeparator();
    DashboardPanel::fillMenu(menu, pos);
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
        info_->setText(cursorHint());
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
        QString line = (c->unit.isEmpty() ? c->name : QStringLiteral("%1 [%2]").arg(c->name, c->unit)) + QLatin1Char(':');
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
                line += QObject::tr("  最小 %1  最大 %2  平均 %3  RMS %4  峰峰 %5")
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

// -------------------------------------------------------------- ValueTile

ValueTile::ValueTile(ChannelPtr channel, QWidget* parent)
    : QFrame(parent)
    , channel_(std::move(channel))
    , value_(QStringLiteral("—"))
{
    setProperty("tile", true);
    connect(&Theme::instance(), &Theme::changed, this, QOverload<>::of(&QWidget::update));
}

// [learn:numeric-refresh]
void ValueTile::refresh()
{
    double latestTime, latestValue;
    if (!channel_->buffer->latest(latestTime, latestValue))
    {
        value_ = QStringLiteral("—");
        detail_.clear();
        overLimit_ = false;
    }
    else
    {
        const auto s = channel_->buffer->stats(latestTime - 1.0, latestTime);  // the last second
        // Rounding errors around zero (1e-13) are shown as 0
        if (std::fabs(latestValue) < s.peakToPeak * 1e-9)
            latestValue = 0.0;
        value_ = fmt(latestValue);
        detail_ = tr("最小 %1   最大 %2   平均 %3").arg(fmt(s.min), fmt(s.max), fmt(s.mean));
        overLimit_ = channel_->alarmEnabled && (s.min < channel_->alarmLow || s.max > channel_->alarmHigh);
    }
    update();
}
// [/learn:numeric-refresh]

void ValueTile::paintEvent(QPaintEvent* event)
{
    QFrame::paintEvent(event);
    const auto& colors = Theme::colors();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF area = QRectF(rect()).adjusted(14, 9, -12, -9);

    // Color bar; the whole frame turns red when a limit is exceeded
    p.setPen(Qt::NoPen);
    p.setBrush(channel_->color);
    p.drawRoundedRect(QRectF(5, 11, 3, height() - 22), 1.5, 1.5);
    if (overLimit_)
    {
        p.setPen(QPen(colors.danger, 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 8, 8);
    }

    QFont nameFont = font();
    nameFont.setPointSize(9);
    nameFont.setBold(true);
    p.setFont(nameFont);
    const double nameHeight = p.fontMetrics().height();
    p.setPen(colors.text);
    const QString name = overLimit_ ? tr("%1（超出上下限）").arg(channel_->name) : channel_->name;
    p.drawText(QRectF(area.left(), area.top(), area.width(), nameHeight), Qt::AlignLeft | Qt::AlignVCenter,
               p.fontMetrics().elidedText(name, Qt::ElideRight, static_cast<int>(area.width())));

    QFont detailFont = font();
    detailFont.setPointSize(8);
    p.setFont(detailFont);
    const double detailHeight = p.fontMetrics().height();
    p.setPen(colors.textMuted);
    p.drawText(QRectF(area.left(), area.bottom() - detailHeight, area.width(), detailHeight), Qt::AlignLeft | Qt::AlignVCenter,
               p.fontMetrics().elidedText(detail_, Qt::ElideRight, static_cast<int>(area.width())));

    // Value and unit in the remaining space. The size is fitted to a text of fixed length, so it does not
    // change with every new value.
    const QRectF space(area.left(), area.top() + nameHeight, area.width(), area.height() - nameHeight - detailHeight);
    QFont valueFont = font();
    valueFont.setBold(true);
    const QString widest = value_.size() > 8 ? value_ : QStringLiteral("-000.000");
    const double unitWidth = channel_->unit.isEmpty() ? 0.0 : QFontMetricsF(nameFont).horizontalAdvance(channel_->unit) * 1.5 + 8;
    valueFont.setPixelSize(100);
    const double widthAt100 = QFontMetricsF(valueFont).horizontalAdvance(widest);
    const double fit = std::min((space.height() - 2) / 1.2, 100.0 * (space.width() - unitWidth) / widthAt100);
    valueFont.setPixelSize(static_cast<int>(std::clamp(fit, 12.0, 64.0)));
    p.setFont(valueFont);
    p.setPen(overLimit_ ? colors.danger : colors.text);
    const double width = p.fontMetrics().horizontalAdvance(value_);
    p.drawText(space, Qt::AlignLeft | Qt::AlignVCenter, value_);
    if (!channel_->unit.isEmpty())
    {
        QFont unitFont = font();
        unitFont.setPointSize(12);
        p.setFont(unitFont);
        p.setPen(colors.textMuted);
        p.drawText(QRectF(space.left() + width + 8, space.top(), space.width() - width, space.height()), Qt::AlignLeft | Qt::AlignVCenter,
                   channel_->unit);
    }
}

// ----------------------------------------------------------- NumericPanel

NumericPanel::NumericPanel(const AppContext& context, QWidget* parent)
    : DashboardPanel(context, parent)
{
    setTitle(typeName());
    body_ = new QWidget(this);
    grid_ = new QGridLayout(body_);
    grid_->setContentsMargins(0, 2, 0, 0);
    grid_->setSpacing(8);
    empty_ = new QLabel(tr("沒有要顯示的通道"), body_);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setProperty("muted", true);
    grid_->addWidget(empty_, 0, 0);
    setBody(body_);
}

void NumericPanel::rebuild()
{
    for (auto* tile : tiles_)
        delete tile;
    tiles_.clear();
    for (const auto& channel : channels())
        tiles_.push_back(new ValueTile(channel, body_));
    empty_->setVisible(tiles_.empty());
    columns_ = 0;
    relayout();
    dirty_ = false;
}

void NumericPanel::relayout()
{
    const int count = static_cast<int>(tiles_.size());
    if (count == 0)
        return;
    // As many columns as fit, but no row with a single leftover tile (4 tiles: 4 or 2 columns, not 3)
    int columns = std::clamp(body_->width() / 215, 1, count);
    while (columns > 2 && count > columns && count % columns == 1)
        --columns;
    if (columns == columns_)
        return;
    const int oldRows = grid_->rowCount();
    columns_ = columns;
    for (int i = 0; i < count; ++i)
        grid_->addWidget(tiles_[i], i / columns, i % columns);
    for (int c = 0; c < grid_->columnCount(); ++c)
        grid_->setColumnStretch(c, c < columns ? 1 : 0);
    for (int r = 0; r < oldRows; ++r)
        grid_->setRowStretch(r, 0);
    for (auto* tile : tiles_)
        tile->show();
}

void NumericPanel::resizeEvent(QResizeEvent* event)
{
    DashboardPanel::resizeEvent(event);
    relayout();
}

ChannelPtr NumericPanel::channelAt(const QPoint& pos) const
{
    for (auto* tile : tiles_)
        if (tile->rect().contains(tile->mapFrom(this, pos)))
            return tile->channel();
    return nullptr;
}

void NumericPanel::refresh()
{
    const auto list = channels();
    bool same = !dirty_ && list.size() == tiles_.size();
    for (size_t i = 0; same && i < list.size(); ++i)
        same = list[i] == tiles_[i]->channel();
    if (!same)
        rebuild();

    // Ten updates per second are enough to read a number
    if (same && sinceRefresh_.isValid() && sinceRefresh_.elapsed() < 100)
        return;
    sinceRefresh_.start();
    for (auto* tile : tiles_)
        tile->refresh();
}

}  // namespace daq_studio
