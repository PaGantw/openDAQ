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

#include <QDateTime>
#include <QObject>
#include <QString>

#include <atomic>
#include <deque>
#include <map>
#include <mutex>
#include <vector>

#include "core/acquisition_engine.h"

namespace daq_studio
{

class ChannelRegistry;

struct AlarmEvent
{
    QDateTime time;
    double seconds = 0.0;  // acquisition time of the first sample outside the limits
    QString channel;
    QString unit;
    double value = 0.0;  // worst value while outside the limits (the value that triggered it for "cleared" events)
    double limit = 0.0;
    bool high = false;      // true: above the upper limit, false: below the lower limit
    bool cleared = false;   // true: the channel is back inside its limits
};

// Watches the limits of every channel (Channel::alarmEnabled / alarmLow / alarmHigh) and keeps an event log.
// Register with engine.addSink(). All signals are queued to the thread of the monitor.
class AlarmMonitor : public QObject, public SampleSink
{
    Q_OBJECT

public:
    explicit AlarmMonitor(ChannelRegistry& registry, QObject* parent = nullptr);

    // Hysteresis (percent of the span between the limits): after an alarm the value must come back by this much
    // inside the limits before it is cleared. Delay: the value must stay outside this many seconds before the alarm
    // is raised. Both 0 = every sample counts.
    void setHysteresisPercent(double percent) { hysteresisPercent_ = percent; }
    void setDelaySeconds(double seconds) { delaySeconds_ = seconds; }
    double hysteresisPercent() const { return hysteresisPercent_; }
    double delaySeconds() const { return delaySeconds_; }

    void reset();  // forget the current state (call when acquisition starts)
    std::vector<AlarmEvent> events() const;
    void clearEvents();
    int activeCount() const;                    // channels that are outside their limits right now
    QStringList activeChannels() const;

    void onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n) override;

Q_SIGNALS:
    void alarmChanged(const AlarmEvent& event);

private:
    struct State
    {
        bool active = false;
        bool high = false;
        double worst = 0.0;
        QString name;
        bool pending = false;     // outside the limits, waiting for the delay to pass
        double pendingSince = 0.0;
        double pendingWorst = 0.0;
    };
    std::atomic<double> hysteresisPercent_{0.0};
    std::atomic<double> delaySeconds_{0.0};
    ChannelRegistry& registry_;
    mutable std::mutex mutex_;
    std::map<const Channel*, State> states_;
    std::deque<AlarmEvent> events_;
};

}  // namespace daq_studio
