/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QWidget>

#include <vector>

#include "core/channel.h"

namespace daq_studio
{

// Time plot (Y over t) for several channels. Live mode follows the newest sample; static mode shows a fixed
// time range that can be zoomed (mouse wheel) and panned (drag). Two vertical cursors can be placed with
// left click (A) and Shift + left click (B); the context menu is left to the owner of the plot.
class YtPlotWidget : public QWidget
{
    Q_OBJECT

public:
    enum class Layout
    {
        Lanes,    // every channel gets its own band and scale
        Overlay,  // all channels share one scale
    };

    explicit YtPlotWidget(QWidget* parent = nullptr);

    void setChannels(const std::vector<ChannelPtr>& channels);
    void setLayoutMode(Layout layout);
    Layout layoutMode() const { return layout_; }

    void setLive(bool live);
    bool live() const { return live_; }
    void setWindowSeconds(double seconds);
    double windowSeconds() const { return window_; }
    void setView(double t0, double span);  // static mode
    void fitToData();
    void setCursorsEnabled(bool enabled);

    bool hasCursorA() const { return hasA_; }
    bool hasCursorB() const { return hasB_; }
    double cursorA() const { return cursorA_; }
    double cursorB() const { return cursorB_; }
    void clearCursors();
    ChannelPtr channelAt(const QPointF& pos) const;  // null when the channels share one graph
    void placeCursor(bool second, double x);  // x in widget coordinates; second = cursor B
    double viewStart() const { return viewStart_; }
    double viewEnd() const { return viewStart_ + viewSpan_; }

    QSize sizeHint() const override { return {720, 380}; }

Q_SIGNALS:
    void cursorsChanged();
    void viewChanged();

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;

private:
    struct LaneRange
    {
        double lo = 0, hi = 1;
        bool valid = false;
    };

    QRectF plotRect() const;
    double newestTime() const;
    void currentView(double& t0, double& t1) const;
    double xToTime(double x) const;
    double timeToX(double t) const;

    std::vector<ChannelPtr> channels_;
    std::vector<LaneRange> ranges_;
    Layout layout_ = Layout::Lanes;
    bool live_ = true;
    double window_ = 10.0;
    double viewStart_ = 0.0, viewSpan_ = 10.0;
    bool cursorsEnabled_ = true;
    bool hasA_ = false, hasB_ = false;
    double cursorA_ = 0.0, cursorB_ = 0.0;
    bool dragging_ = false;
    QPointF dragStart_;
    double dragViewStart_ = 0.0;
};

}  // namespace daq_studio
