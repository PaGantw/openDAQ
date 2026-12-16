#include "ui/yt_plot_widget.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <limits>

namespace daq_studio
{

namespace
{

constexpr double kLeft = 78, kRight = 12, kTop = 8, kBottom = 24;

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
    setBackgroundRole(QPalette::Base);
    setAutoFillBackground(true);
}

void YtPlotWidget::setChannels(const std::vector<ChannelPtr>& channels)
{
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
        t1 = newestTime();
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
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, false);
    const QColor bg = palette().color(QPalette::Base);
    const QColor fg = palette().color(QPalette::Text);
    const QColor grid = fg.lightness() > 128 ? QColor(70, 70, 70) : QColor(220, 220, 220);
    p.fillRect(rect(), bg);

    const QRectF area = plotRect();
    if (area.width() < 20 || area.height() < 20)
        return;

    double t0, t1;
    currentView(t0, t1);
    const int n = static_cast<int>(channels_.size());
    if (ranges_.size() != channels_.size())
        ranges_.assign(channels_.size(), LaneRange{});

    // Time axis grid
    const double tStep = niceStep(t1 - t0, std::max(2, static_cast<int>(area.width() / 90)));
    p.setFont(QFont(font().family(), 8));
    for (double t = std::ceil(t0 / tStep) * tStep; t <= t1; t += tStep)
    {
        const double x = timeToX(t);
        p.setPen(grid);
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        p.setPen(fg);
        p.drawText(QRectF(x - 40, area.bottom() + 3, 80, 16), Qt::AlignCenter, QString::number(t, 'g', 6) + QStringLiteral(" s"));
    }
    p.setPen(fg);
    p.drawRect(area);

    if (n == 0)
    {
        p.drawText(area, Qt::AlignCenter, tr("沒有要顯示的通道"));
        return;
    }

    // Shared range for overlay mode
    double overlayLo = std::numeric_limits<double>::infinity(), overlayHi = -overlayLo;

    struct Prepared
    {
        std::vector<double> minV, maxV;
        std::vector<double> t, v;
        bool polyline = false;
        bool hasData = false;
    };
    std::vector<Prepared> prepared(n);
    const int bins = std::max(1, static_cast<int>(area.width()));

    for (int i = 0; i < n; ++i)
    {
        auto& pr = prepared[i];
        const auto& buf = channels_[i]->buffer;
        std::vector<double> tt, vv;
        buf->copyRange(t0, t1, tt, vv, static_cast<size_t>(bins) * 3);
        if (tt.empty())
            continue;
        pr.hasData = true;
        if (tt.size() < static_cast<size_t>(bins) * 2)
        {
            pr.polyline = true;
            pr.t = std::move(tt);
            pr.v = std::move(vv);
        }
        else
        {
            buf->envelope(t0, t1, bins, pr.minV, pr.maxV);
        }
        double lo = std::numeric_limits<double>::infinity(), hi = -lo;
        if (pr.polyline)
        {
            for (double x : pr.v)
            {
                lo = std::min(lo, x);
                hi = std::max(hi, x);
            }
        }
        else
        {
            for (int b = 0; b < bins; ++b)
            {
                if (pr.minV[b] <= pr.maxV[b])
                {
                    lo = std::min(lo, pr.minV[b]);
                    hi = std::max(hi, pr.maxV[b]);
                }
            }
        }
        if (lo <= hi)
        {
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
            {
                range.lo = lo;
                range.hi = hi;
                range.valid = true;
            }
            else
            {
                // expand immediately, shrink slowly so that the view does not jitter
                range.lo = lo < range.lo ? lo : range.lo + (lo - range.lo) * 0.1;
                range.hi = hi > range.hi ? hi : range.hi + (hi - range.hi) * 0.1;
            }
            overlayLo = std::min(overlayLo, range.lo);
            overlayHi = std::max(overlayHi, range.hi);
        }
    }

    const double laneHeight = layout_ == Layout::Lanes ? area.height() / n : area.height();
    for (int i = 0; i < n; ++i)
    {
        const auto& channel = channels_[i];
        const QRectF lane = layout_ == Layout::Lanes ? QRectF(area.left(), area.top() + i * laneHeight, area.width(), laneHeight) : area;
        double lo = ranges_[i].lo, hi = ranges_[i].hi;
        if (layout_ == Layout::Overlay && overlayLo < overlayHi)
        {
            lo = overlayLo;
            hi = overlayHi;
        }
        if (!(hi > lo))
        {
            lo = -1;
            hi = 1;
        }

        auto yOf = [&](double v) { return lane.bottom() - (v - lo) / (hi - lo) * lane.height(); };

        // Value grid and labels
        if (layout_ == Layout::Lanes || i == 0)
        {
            const double step = niceStep(hi - lo, std::max(2, static_cast<int>(lane.height() / 32)));
            p.setFont(QFont(font().family(), 8));
            for (double v = std::ceil(lo / step) * step; v <= hi; v += step)
            {
                const double y = yOf(v);
                p.setPen(grid);
                p.drawLine(QPointF(lane.left(), y), QPointF(lane.right(), y));
                p.setPen(layout_ == Layout::Lanes ? channel->color.darker(130) : fg);
                p.drawText(QRectF(2, y - 8, kLeft - 6, 16), Qt::AlignRight | Qt::AlignVCenter, formatValue(v));
            }
        }
        if (layout_ == Layout::Lanes && i > 0)
        {
            p.setPen(fg);
            p.drawLine(QPointF(lane.left(), lane.top()), QPointF(lane.right(), lane.top()));
        }

        // Signal
        const auto& pr = prepared[i];
        p.setClipRect(lane);
        QPen pen(channel->color, 1.0);
        p.setPen(pen);
        if (pr.hasData)
        {
            if (pr.polyline)
            {
                QPainterPath path;
                for (size_t k = 0; k < pr.t.size(); ++k)
                {
                    const QPointF pt(timeToX(pr.t[k]), yOf(pr.v[k]));
                    if (k == 0)
                        path.moveTo(pt);
                    else
                        path.lineTo(pt);
                }
                p.drawPath(path);
            }
            else
            {
                for (int b = 0; b < bins; ++b)
                {
                    if (pr.minV[b] > pr.maxV[b])
                        continue;
                    const double x = area.left() + b + 0.5;
                    p.drawLine(QPointF(x, yOf(pr.minV[b])), QPointF(x, yOf(pr.maxV[b]) - 0.0));
                }
            }
        }
        p.setClipping(false);

        // Legend with the latest value
        double tl, vl;
        QString text = channel->name;
        if (channel->buffer->latest(tl, vl))
            text += QStringLiteral("  %1 %2").arg(formatValue(vl), channel->unit);
        p.setFont(QFont(font().family(), 9, QFont::Bold));
        const double legendY = layout_ == Layout::Lanes ? lane.top() + 3 : lane.top() + 3 + i * 16;
        p.setPen(channel->color);
        p.fillRect(QRectF(lane.left() + 6, legendY + 3, 10, 10), channel->color);
        p.setPen(fg);
        p.drawText(QRectF(lane.left() + 20, legendY, lane.width() - 24, 16), Qt::AlignLeft | Qt::AlignVCenter, text);
    }

    // Cursors
    auto drawCursor = [&](double t, const QString& label, const QColor& color)
    {
        if (t < t0 || t > t1)
            return;
        const double x = timeToX(t);
        p.setPen(QPen(color, 1, Qt::DashLine));
        p.drawLine(QPointF(x, area.top()), QPointF(x, area.bottom()));
        p.setPen(color);
        p.setFont(QFont(font().family(), 9, QFont::Bold));
        p.drawText(QPointF(x + 3, area.top() + 24), label);
    };
    if (hasA_)
        drawCursor(cursorA_, QStringLiteral("A"), QColor(220, 90, 0));
    if (hasB_)
        drawCursor(cursorB_, QStringLiteral("B"), QColor(0, 120, 200));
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
        cursorA_ = xToTime(event->position().x());
        hasA_ = true;
        update();
        Q_EMIT cursorsChanged();
    }
    else if (event->button() == Qt::RightButton && cursorsEnabled_)
    {
        cursorB_ = xToTime(event->position().x());
        hasB_ = true;
        update();
        Q_EMIT cursorsChanged();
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
        {
            cursorA_ = xToTime(event->position().x());
            hasA_ = true;
            update();
            Q_EMIT cursorsChanged();
        }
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
