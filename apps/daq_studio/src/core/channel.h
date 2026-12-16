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

#include <QColor>
#include <QString>
#include <QStringList>

#include <atomic>
#include <memory>
#include <vector>

#include <opendaq/opendaq.h>

#include "core/sample_buffer.h"

namespace daq_studio
{

// One measurement channel shown in the UI: either a numeric openDAQ signal or a math (computed) channel.
// Settings that the acquisition thread reads are atomic so the UI can change them while running.
struct Channel
{
    QString id;          // openDAQ global id, or "math:<n>" for computed channels
    QString name;        // display name (user editable)
    QString deviceName;  // owning device, empty for math channels
    QString groupName;   // channel / function block that owns the signal
    QString unit;        // display unit (user editable)
    QString deviceUnit;  // unit reported by the device, empty when it reports none
    QString storageKey;  // identifies the channel across sessions: connection string + signal path
    double sampleRate = 0.0;  // Hz, 0 = unknown
    bool isMath = false;
    QColor color;

    std::atomic<bool> enabled{false};  // acquire and show
    std::atomic<double> scaleA{1.0};   // y = a * x + b - tare
    std::atomic<double> scaleB{0.0};
    std::atomic<double> tare{0.0};

    // Alarm limits (checked by the alarm service)
    std::atomic<bool> alarmEnabled{false};
    std::atomic<double> alarmLow{0.0};
    std::atomic<double> alarmHigh{0.0};

    // Math channels only
    QString mathExpression;          // e.g. "a*2+b"
    QStringList mathInputs;          // channel ids bound to the variables a, b, c ...
    QString mathFilterType;          // "", "lowpass", "highpass", "bandpass", "movavg", "integral", "derivative"
    double mathFilterCutoff = 100.0; // Hz (second cutoff in mathFilterCutoff2 for bandpass)
    double mathFilterCutoff2 = 200.0;
    int mathFilterOrder = 2;
    int mathWindow = 10;             // moving average length

    // Missing data in the current acquisition (written by the acquisition thread)
    std::atomic<uint64_t> gapCount{0};
    std::atomic<uint64_t> lostSamples{0};

    daq::SignalPtr signal;  // null for math channels
    std::shared_ptr<SampleBuffer> buffer = std::make_shared<SampleBuffer>();

    // [learn:scaling]
    double apply(double raw) const { return scaleA.load() * raw + scaleB.load() - tare.load(); }
    // [/learn:scaling]
};

using ChannelPtr = std::shared_ptr<Channel>;

}  // namespace daq_studio
