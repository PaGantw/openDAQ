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
        for (size_t i = 0; i < n; ++i)
        {
            const bool above = v[i] > high;
            const bool below = v[i] < low;
            if (above || below)
            {
                if (!state.active)
                {
                    state.active = true;
                    state.high = above;
                    state.worst = v[i];
                    AlarmEvent e;
                    e.time = QDateTime::currentDateTime();
                    e.seconds = t[i];
                    e.channel = channel->name;
                    e.unit = channel->unit;
                    e.value = v[i];
                    e.limit = above ? high : low;
                    e.high = above;
                    raised.push_back(e);
                }
                else
                {
                    state.worst = state.high ? std::max(state.worst, v[i]) : std::min(state.worst, v[i]);
                }
            }
            else if (state.active)
            {
                state.active = false;
                AlarmEvent e;
                e.time = QDateTime::currentDateTime();
                e.seconds = t[i];
                e.channel = channel->name;
                e.unit = channel->unit;
                e.value = state.worst;
                e.limit = state.high ? high : low;
                e.high = state.high;
                e.cleared = true;
                raised.push_back(e);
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
