#include "ui/yt_plot_widget.h"

#include "ui/app_options.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include "ui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace daq_studio
{

namespace
{

constexpr double kLeft = 64, kRight = 10, kTop = 6, kBottom = 24, kLaneGap = 7;

// Rounds a range outward to "nice" tick values and returns the tick step.
double niceStep(double range, int targetTicks)
{
    if (range <= 0)
        return 1.0;
    const double raw = range / targetTicks;
    const double mag = std::pow(10.0, std::floor(std::log10(raw)));
    const double norm = raw / mag;
    double step = 10;
    if (norm < 1.5)
        step = 1;
    else if (norm < 3)
        step = 2;
    else if (norm < 7)
        step = 5;
    return step * mag;
}

QString formatValue(double v)
{
    const double a = std::fabs(v);
    if (a != 0 && (a >= 1e5 || a < 1e-3))
        return QString::number(v, 'g', 4);
    return QString::number(v, 'f', a >= 100 ? 1 : (a >= 10 ? 2 : 3));
}

}  // namespace

YtPlotWidget::YtPlotWidget(QWidget* parent)
    : QWidget(parent)
{
    setMinimumSize(240, 140);
    setMouseTracking(false);
    setAccessibleName(tr("波形圖"));
    connect(&Theme::instance(), &Theme::changed, this, QOverload<>::of(&QWidget::update));
}

void YtPlotWidget::setChannels(const std::vector<ChannelPtr>& channels)
{
    if (channels == channels_)
        return;
    channels_ = channels;
    ranges_.assign(channels_.size(), LaneRange{});
    update();
}

void YtPlotWidget::setLayoutMode(Layout layout)
{
    layout_ = layout;
    ranges_.assign(channels_.size(), LaneRange{});
    update();
}

void YtPlotWidget::setLive(bool live)
{
    if (live == live_)
        return;
    if (!live)
    {
        // Freeze the current live view
        double t0, t1;
        currentView(t0, t1);
        viewStart_ = t0;
        viewSpan_ = t1 - t0;
    }
    live_ = live;
    update();
    Q_EMIT viewChanged();
}

void YtPlotWidget::setWindowSeconds(double seconds)
{
    window_ = std::max(seconds, 1e-3);
    update();
}

void YtPlotWidget::setView(double t0, double span)
{
    viewStart_ = t0;
    viewSpan_ = std::max(span, 1e-9);
    live_ = false;
    update();
    Q_EMIT viewChanged();
}

void YtPlotWidget::fitToData()
{
    double lo = std::numeric_limits<double>::infinity(), hi = -lo;
    for (const auto& c : channels_)
    {
        double t0, t1, v;
        if (c->buffer->oldestTime(t0) && c->buffer->latest(t1, v))
        {
            lo = std::min(lo, t0);
            hi = std::max(hi, t1);
        }
    }
    if (lo < hi)
        setView(lo, hi - lo);
}

void YtPlotWidget::setCursorsEnabled(bool enabled)
{
    cursorsEnabled_ = enabled;
}

void YtPlotWidget::clearCursors()
{
    hasA_ = hasB_ = false;
    update();
    Q_EMIT cursorsChanged();
}

ChannelPtr YtPlotWidget::channelAt(const QPointF& pos) const
{
    const QRectF area = plotRect();
    if (layout_ != Layout::Lanes || channels_.empty() || !area.contains(pos))
        return nullptr;
    const double pitch = (area.height() + kLaneGap) / static_cast<double>(channels_.size());
    const auto lane = static_cast<size_t>((pos.y() - area.top()) / pitch);
    return channels_[std::min(lane, channels_.size() - 1)];
}

void YtPlotWidget::placeCursor(bool second, double x)
{
    (second ? cursorB_ : cursorA_) = xToTime(x);
    (second ? hasB_ : hasA_) = true;
    update();
    Q_EMIT cursorsChanged();
}

double YtPlotWidget::newestTime() const
{
    double newest = 0;
    for (const auto& c : channels_)
    {
        double t, v;
        if (c->buffer->latest(t, v))
            newest = std::max(newest, t);
    }
    return newest;
}

void YtPlotWidget::currentView(double& t0, double& t1) const
{
    if (live_)
    {
        t1 = std::max(newestTime(), window_);  // fill the plot from the left until it is full
        t0 = t1 - window_;
    }
    else
    {
        t0 = viewStart_;
        t1 = viewStart_ + viewSpan_;
    }
}

QRectF YtPlotWidget::plotRect() const
{
    return QRectF(kLeft, kTop, width() - kLeft - kRight, height() - kTop - kBottom);
}

double YtPlotWidget::xToTime(double x) const
{
    double t0, t1;
    currentView(t0, t1);
    const auto r = plotRect();
    return t0 + (x - r.left()) / r.width() * (t1 - t0);
}

double YtPlotWidget::timeToX(double t) const
{
    double t0, t1;
    currentView(t0, t1);
    const auto r = plotRect();
    return r.left() + (t - t0) / (t1 - t0) * r.width();
}

void YtPlotWidget::paintEvent(QPaintEvent*)
{
    const auto& colors = Theme::colors();
    QPainter p(this);
    p.fillRect(rect(), colors.surface);

    const QRectF area = plotRect();
    if (area.width() < 20 || area.height() < 20)
        return;

    const int n = static_cast<int>(channels_.size());
    if (n == 0)
    {
        p.setPen(colors.textMuted);
        p.drawText(rect(), Qt::AlignCenter, tr("還沒有波形可以顯示\n\n加入裝置後按「開始擷取」，或在通道表勾選要顯示的通道"));
        return;
    }

    double t0, t1;
    currentView(t0, t1);
    // Fixed for the whole picture: new samples arrive while it is drawn
    const auto xOf = [&](double t) { return area.left() + (t - t0) / (t1 - t0) * area.width(); };
    if (ranges_.size() != channels_.size())
        ranges_.assign(channels_.size(), LaneRange{});

    const bool lanes = layout_ == Layout::Lanes;
    const double laneHeight = lanes ? (area.height() - (n - 1) * kLaneGap) / n : area.height();
    const auto laneRect = [&](int i)
    { return lanes ? QRectF(area.left(), area.top() + i * (laneHeight + kLaneGap), area.width(), laneHeight) : area; };

    // Time axis
    QFont small = font();
    small.setPointSize(8);
    p.setFont(small);
    const double tStep = niceStep(t1 - t0, std::max(2, static_cast<int>(area.width() / 90)));
    for (auto k = static_cast<int64_t>(std::ceil(t0 / tStep)); k * tStep <= t1; ++k)
    {
        const double x = xOf(k * tStep);
        p.setPen(colors.grid);
        for (int i = 0; i < (lanes ? n : 1); ++i)
            p.drawLine(QPointF(x, laneRect(i).top()), QPointF(x, laneRect(i).bottom()));
        p.setPen(colors.textMuted);
        p.drawText(QRectF(x - 40, area.bottom() + 4, 80, 16), Qt::AlignCenter, QString::number(k * tStep, 'g', 6) + QStringLiteral(" s"));
    }

    // [learn:draw-signal]
    // One entry per channel: either all samples (few) or the minimum and maximum of every pixel column (many).
    struct Prepared
    {
        std::vector<double> minV, maxV;
        std::vector<double> t, v;
        bool polyline = false;
        bool hasData = false;
    };
    std::vector<Prepared> prepared(n);
    const int bins = std::max(1, static_cast<int>(area.width()));
    const double inf = std::numeric_limits<double>::infinity();
    double overlayLo = inf, overlayHi = -inf;

    for (int i = 0; i < n; ++i)
    {
        auto& pr = prepared[i];
        const auto& buffer = channels_[i]->buffer;
        const bool everyPoint = AppOptions::instance().allPoints();
        const size_t pointLimit = everyPoint ? static_cast<size_t>(AppOptions::instance().maxPoints()) : static_cast<size_t>(bins) * 3;
        buffer->copyRange(t0, t1, pr.t, pr.v, pointLimit);
        if (pr.t.empty())
            continue;
        pr.hasData = true;
        pr.polyline = everyPoint ? pr.t.size() < pointLimit : pr.t.size() < static_cast<size_t>(bins) * 2;

        double lo = inf, hi = -inf;
        if (pr.polyline)
        {
            const auto minMax = std::minmax_element(pr.v.begin(), pr.v.end());
            lo = *minMax.first;
            hi = *minMax.second;
        }
        else
        {
            buffer->envelope(t0, t1, bins, pr.minV, pr.maxV);
            for (int b = 0; b < bins; ++b)
            {
                lo = std::min(lo, pr.minV[b]);  // empty columns are +inf / -inf
                hi = std::max(hi, pr.maxV[b]);
            }
        }
        // [/learn:draw-signal]
        if (!(lo <= hi))
            continue;
        if (hi - lo < 1e-12)
        {
            lo -= 0.5;
            hi += 0.5;
        }
        const double margin = (hi - lo) * 0.08;
        lo -= margin;
        hi += margin;
        auto& range = ranges_[i];
        if (!range.valid)
            range = {lo, hi, true};
        else
        {
            // expand immediately, shrink slowly so that the view does not jitter
            range.lo = lo < range.lo ? lo : range.lo + (lo - range.lo) * 0.1;
            range.hi = hi > range.hi ? hi : range.hi + (hi - range.hi) * 0.1;
        }
        overlayLo = std::min(overlayLo, range.lo);
        overlayHi = std::max(overlayHi, range.hi);
    }

    double legendX = area.left() + 8;
    for (int i = 0; i < n; ++i)
    {
        const auto& channel = channels_[i];
        const QRectF lane = laneRect(i);
        double lo = ranges_[i].lo, hi = ranges_[i].hi;
        if (!lanes && overlayLo < overlayHi)
        {
            lo = overlayLo;
            hi = overlayHi;
        }
        if (!(hi > lo))
        {
            lo = -1;
            hi = 1;
        }
        const auto yOf = [&](double v) { return lane.bottom() - (v - lo) / (hi - lo) * lane.height(); };

        // Value grid and labels
        if (lanes || i == 0)
        {
            p.setFont(small);
            const double step = niceStep(hi - lo, std::max(2, static_cast<int>(lane.height() / 34)));
            for (auto k = static_cast<int64_t>(std::ceil(lo / step)); k * step <= hi; ++k)
            {
                const double y = yOf(k * step);
                p.setPen(colors.grid);
                p.drawLine(QPointF(lane.left(), y), QPointF(lane.right(), y));
                if (y - lane.top() < 6 || lane.bottom() - y < 6)
                    continue;  // would overlap the label of the next lane
                p.setPen(colors.textMuted);
                p.drawText(QRectF(2, y - 8, kLeft - 8, 16), Qt::AlignRight | Qt::AlignVCenter, formatValue(k * step));
            }
            p.setPen(colors.border);
            p.setBrush(Qt::NoBrush);
            p.drawRect(lane);
        }

        // [learn:draw-signal]
        const auto& pr = prepared[i];
        const auto gaps = AppOptions::instance().showGaps() ? channel->buffer->gaps(t0, t1) : std::vector<std::pair<double, double>>{};
        p.save();
        p.setClipRect(lane.adjusted(1, 1, 0, 0));
        p.setPen(QPen(channel->color, 1.3));
        if (pr.hasData && pr.polyline)
        {
            p.setRenderHint(QPainter::Antialiasing);
            QPainterPath path;
            // With many samples per pixel column only the first, lowest, highest and last one of a column are drawn:
            // the picture is the same as with every sample, but a line with 400000 points takes seconds to paint.
            const bool reduce = pr.t.size() > static_cast<size_t>(bins) * 8;
            QPointF low, high, last;
            int column = -1;
            const auto finishColumn = [&]
            {
                if (column < 0)
                    return;
                path.lineTo(low.x() <= high.x() ? low : high);
                path.lineTo(low.x() <= high.x() ? high : low);
                path.lineTo(last);
                column = -1;
            };
            size_t gap = 0;
            for (size_t k = 0; k < pr.t.size(); ++k)
            {
                // Missing data: start a new line instead of connecting the samples before and after
                bool connected = k > 0;
                while (gap < gaps.size() && gaps[gap].second <= pr.t[k])
                {
                    connected = connected && pr.t[k - 1] > gaps[gap].first;
                    ++gap;
                }
                const QPointF point(xOf(pr.t[k]), yOf(pr.v[k]));
                if (reduce)
                {
                    const int c = std::max(0, static_cast<int>(point.x()));
                    if (!connected || c != column)
                    {
                        finishColumn();
                        if (connected)
                            path.lineTo(point);
                        else
                            path.moveTo(point);
                        column = c;
                        low = high = point;
                    }
                    if (point.y() < high.y())
                        high = point;
                    if (point.y() > low.y())
                        low = point;
                    last = point;
                }
                else if (connected)
                    path.lineTo(point);
                else
                    path.moveTo(point);
            }
            finishColumn();
            p.drawPath(path);
        }
        else if (pr.hasData)
        {
            // One vertical line per pixel column, extended so that it touches the previous column
            double lastLo = inf, lastHi = -inf;
            for (int b = 0; b < bins; ++b)
            {
                if (pr.minV[b] > pr.maxV[b])
                {
                    lastLo = inf;
                    lastHi = -inf;
                    continue;
                }
                double from = pr.minV[b], to = pr.maxV[b];
                if (lastLo <= lastHi)
                {
                    from = std::min(from, lastHi);
                    to = std::max(to, lastLo);
                }
                const double x = area.left() + b + 0.5;
                p.drawLine(QPointF(x, yOf(from)), QPointF(x, yOf(to) - 0.5));
                lastLo = pr.minV[b];
                lastHi = pr.maxV[b];
            }
        }
        // [/learn:draw-signal]

        for (const auto& gap : gaps)
        {
            const double x0 = xOf(gap.first);
            const double x1 = std::max(xOf(gap.second), x0 + 2);
            QColor shade = colors.warning;
            shade.setAlpha(70);
            p.fillRect(QRectF(x0, lane.top(), x1 - x0, lane.height()), shade);
            p.fillRect(QRectF(x0 - 2, lane.top(), x1 - x0 + 4, 4), colors.warning);
        }
        p.restore();

        // Legend with the latest value
        double latestTime, latestValue;
        QString text = channel->name;
        const bool hasLatest = channel->buffer->latest(latestTime, latestValue);
        if (hasLatest && std::fabs(latestValue) < (hi - lo) * 1e-9)
            latestValue = 0.0;  // rounding error
        if (hasLatest)
            text += QStringLiteral("   %1 %2").arg(formatValue(latestValue), channel->unit);
        QFont bold = font();
        bold.setPointSize(9);
        bold.setBold(true);
        p.setFont(bold);
        const double textWidth = p.fontMetrics().horizontalAdvance(text);
        QRectF chip(lanes ? lane.left() + 8 : legendX, lane.top() + 6, textWidth + 28, 20);
        QColor chipColor = colors.surface;
        chipColor.setAlpha(225);
        p.save();
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(Qt::NoPen);
        p.setBrush(chipColor);
        p.drawRoundedRect(chip, 5, 5);
        p.setBrush(channel->color);
        p.drawEllipse(QPointF(chip.left() + 10, chip.center().y()), 4, 4);
        p.setPen(colors.text);
        p.drawText(chip.adjusted(20, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, text);
        p.restore();
        legendX += chip.width() + 4;
    }

    // Cursors
    const auto drawCursor = [&](double t, const QString& label, const QColor& color)
    {
        if (t < t0 || t > t1)
            return;
        const double x = xOf(t);
        p.setPen(QPen(color, 1.4, Qt::DashLine));
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        const QRectF tag(x + 1, area.bottom() - 18, 18, 18);
        p.fillRect(tag, color);
        p.setPen(colors.surface);
        p.drawText(tag, Qt::AlignCenter, label);
    };
    if (hasA_)
        drawCursor(cursorA_, QStringLiteral("A"), colors.danger);
    if (hasB_)
        drawCursor(cursorB_, QStringLiteral("B"), colors.accent);
}

void YtPlotWidget::mousePressEvent(QMouseEvent* event)
{
    if (!plotRect().contains(event->position()))
        return;
    if (event->button() == Qt::LeftButton && (event->modifiers() & Qt::ShiftModifier) == 0 && !live_)
    {
        // Drag to pan in static mode, plain click (without move) places cursor A on release
        dragging_ = true;
        dragStart_ = event->position();
        dragViewStart_ = viewStart_;
    }
    else if (event->button() == Qt::LeftButton && cursorsEnabled_)
    {
        placeCursor((event->modifiers() & Qt::ShiftModifier) != 0, event->position().x());
    }
}

void YtPlotWidget::mouseMoveEvent(QMouseEvent* event)
{
    if (!dragging_)
        return;
    const double dx = event->position().x() - dragStart_.x();
    viewStart_ = dragViewStart_ - dx / plotRect().width() * viewSpan_;
    update();
    Q_EMIT viewChanged();
}

void YtPlotWidget::mouseReleaseEvent(QMouseEvent* event)
{
    if (dragging_)
    {
        dragging_ = false;
        const double moved = std::fabs(event->position().x() - dragStart_.x());
        if (moved < 3 && cursorsEnabled_)
            placeCursor(false, event->position().x());
    }
}

void YtPlotWidget::wheelEvent(QWheelEvent* event)
{
    if (live_)
    {
        // In live mode the wheel changes the time window
        window_ = std::clamp(window_ * (event->angleDelta().y() > 0 ? 0.8 : 1.25), 0.01, 36000.0);
        update();
        Q_EMIT viewChanged();
        return;
    }
    const double factor = event->angleDelta().y() > 0 ? 0.8 : 1.25;
    const double anchor = xToTime(event->position().x());
    const double newSpan = std::max(viewSpan_ * factor, 1e-9);
    const double ratio = (anchor - viewStart_) / viewSpan_;
    viewStart_ = anchor - ratio * newSpan;
    viewSpan_ = newSpan;
    update();
    Q_EMIT viewChanged();
}

}  // namespace daq_studio
