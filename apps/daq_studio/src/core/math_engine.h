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

#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/dsp.h"

namespace daq_studio
{

// Computes math channels (formula and/or filter) from the samples of their input channels and
// publishes the result through the acquisition engine, so recording and plots treat it like any channel.
// Inputs are matched sample by sample (same sample rate and start time, as for channels of one device).
class MathEngine : public SampleSink
{
public:
    MathEngine(ChannelRegistry& registry, AcquisitionEngine& engine);

    // Forget filter states and pending samples (call when acquisition starts).
    void reset();
    // Returns an empty string if the formula of the math channel is valid, otherwise the error.
    static QString validate(const Channel& channel);

    void onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n) override;

private:
    struct Input
    {
        std::deque<double> t, v;
    };
    struct State
    {
        QString signature;
        Expression expression;
        std::unique_ptr<Filter> filter;
        std::vector<Input> inputs;
        double rate = 0.0;
    };

    ChannelRegistry& registry_;
    AcquisitionEngine& engine_;
    std::mutex mutex_;
    std::map<QString, State> states_;
};

}  // namespace daq_studio
