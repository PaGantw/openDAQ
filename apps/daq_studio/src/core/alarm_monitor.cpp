#include "core/alarm_monitor.h"

#include <algorithm>

#include "core/channel_registry.h"

namespace daq_studio
{

namespace
{
constexpr size_t MaxEvents = 5000;
}

AlarmMonitor::AlarmMonitor(ChannelRegistry& registry, QObject* parent)
    : QObject(parent)
    , registry_(registry)
{
    qRegisterMetaType<AlarmEvent>("daq_studio::AlarmEvent");
}

void AlarmMonitor::reset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    states_.clear();
}

std::vector<AlarmEvent> AlarmMonitor::events() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return {events_.begin(), events_.end()};
}

void AlarmMonitor::clearEvents()
{
    std::lock_guard<std::mutex> lock(mutex_);
    events_.clear();
}

int AlarmMonitor::activeCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    int n = 0;
    for (const auto& s : states_)
        n += s.second.active ? 1 : 0;
    return n;
}

QStringList AlarmMonitor::activeChannels() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    QStringList names;
    for (const auto& s : states_)
        if (s.second.active)
            names << s.second.name;
    return names;
}

void AlarmMonitor::onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n)
{
    if (n == 0)
        return;
    const double low = channel->alarmLow;
    const double high = channel->alarmHigh;
    // not checked, or limits not set up (both 0)
    const bool check = channel->alarmEnabled && high > low;

    std::vector<AlarmEvent> raised;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (!check)
        {
            states_.erase(channel.get());  // switched off while outside the limits: no longer an alarm
            return;
        }
        State& state = states_[channel.get()];
        state.name = channel->name;
        const double margin = (high - low) * hysteresisPercent_.load() / 100.0;
        const double delay = delaySeconds_.load();
        const auto makeEvent = [&](double time, double value, bool isHigh, bool cleared)
        {
            AlarmEvent e;
            e.time = QDateTime::currentDateTime();
            e.seconds = time;
            e.channel = channel->name;
            e.unit = channel->unit;
            e.value = value;
            e.limit = isHigh ? high : low;
            e.high = isHigh;
            e.cleared = cleared;
            return e;
        };
        for (size_t i = 0; i < n; ++i)
        {
            const bool above = v[i] > high;
            const bool below = v[i] < low;
            // Cleared when well inside the limit that was exceeded (hysteresis). Only this limit counts: with a large
            // hysteresis the value would otherwise have to hit the middle, and the opposite alarm would be missed.
            if (state.active && (state.high ? v[i] <= high - margin : v[i] >= low + margin))
            {
                state.active = false;
                raised.push_back(makeEvent(t[i], state.worst, state.high, true));
            }
            if (above || below)
            {
                if (state.active)
                {
                    state.worst = state.high ? std::max(state.worst, v[i]) : std::min(state.worst, v[i]);
                    continue;
                }
                if (!state.pending || state.high != above)
                {
                    state.pending = true;
                    state.pendingSince = t[i];
                    state.pendingWorst = v[i];
                    state.high = above;
                }
                else
                {
                    state.pendingWorst = state.high ? std::max(state.pendingWorst, v[i]) : std::min(state.pendingWorst, v[i]);
                }
                if (t[i] - state.pendingSince >= delay)
                {
                    state.pending = false;
                    state.active = true;
                    state.worst = state.pendingWorst;
                    raised.push_back(makeEvent(state.pendingSince, state.worst, state.high, false));
                }
            }
            else if (!state.active)
            {
                state.pending = false;  // back inside before the delay passed: no alarm
            }
        }
        for (const auto& e : raised)
        {
            events_.push_back(e);
            if (events_.size() > MaxEvents)
                events_.pop_front();
        }
    }
    for (const auto& e : raised)
        Q_EMIT alarmChanged(e);
}

}  // namespace daq_studio
