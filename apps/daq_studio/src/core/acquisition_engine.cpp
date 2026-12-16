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

#include "core/acquisition_engine.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include "core/daq_session.h"

namespace daq_studio
{

struct AcquisitionEngine::ReaderState
{
    ChannelPtr channel;
    daq::StreamReaderPtr reader;
    double resolution = 1.0;  // seconds per tick
    bool haveStart = false;
    int64_t startTick = 0;
    uint64_t counted = 0;
    double rate = 0.0;
};

namespace
{

double readResolution(const daq::SignalPtr& signal)
{
    try
    {
        const auto domain = signal.getDomainSignal();
        if (domain.assigned())
        {
            const auto descriptor = domain.getDescriptor();
            if (descriptor.assigned())
            {
                const auto res = descriptor.getTickResolution();
                if (res.assigned() && res.getDenominator() != 0)
                    return static_cast<double>(res.getNumerator()) / static_cast<double>(res.getDenominator());
            }
        }
    }
    catch (...)
    {
    }
    return 1.0;
}

}  // namespace

AcquisitionEngine::AcquisitionEngine(QObject* parent)
    : QObject(parent)
{
}

AcquisitionEngine::~AcquisitionEngine()
{
    stop();
}

void AcquisitionEngine::addSink(SampleSink* sink)
{
    std::lock_guard<std::mutex> lock(sinkMutex_);
    if (std::find(sinks_.begin(), sinks_.end(), sink) == sinks_.end())
        sinks_.push_back(sink);
}

void AcquisitionEngine::removeSink(SampleSink* sink)
{
    std::lock_guard<std::mutex> lock(sinkMutex_);
    sinks_.erase(std::remove(sinks_.begin(), sinks_.end(), sink), sinks_.end());
}

void AcquisitionEngine::publish(const ChannelPtr& channel, const double* t, const double* v, size_t n)
{
    if (n == 0)
        return;
    channel->buffer->append(t, v, n);
    std::vector<SampleSink*> sinks;
    {
        std::lock_guard<std::mutex> lock(sinkMutex_);
        sinks = sinks_;
    }
    for (auto* sink : sinks)
        sink->onSamples(channel, t, v, n);
}

QString AcquisitionEngine::start(const std::vector<ChannelPtr>& deviceChannels)
{
    stop();

    std::vector<std::shared_ptr<ReaderState>> readers;
    QStringList failures;
    for (const auto& channel : deviceChannels)
    {
        if (channel->isMath || !channel->signal.assigned())
            continue;
        try
        {
            auto state = std::make_shared<ReaderState>();
            state->channel = channel;
            state->reader = daq::StreamReaderBuilder()
                                .setSignal(channel->signal)
                                .setValueReadType(daq::SampleType::Float64)
                                .setDomainReadType(daq::SampleType::Int64)
                                .setSkipEvents(true)
                                .build();
            state->resolution = readResolution(channel->signal);
            channel->buffer->clear();
            readers.push_back(state);
        }
        catch (const std::exception& e)
        {
            failures << QStringLiteral("%1: %2").arg(channel->name, QString::fromLocal8Bit(e.what()));
        }
    }

    if (readers.empty())
        return failures.isEmpty() ? QStringLiteral("沒有可擷取的通道，請先在通道總表勾選要顯示的通道。") : failures.join(QLatin1Char('\n'));

    stopRequested_ = false;
    running_ = true;
    thread_ = std::thread([this, readers]() mutable { run(std::move(readers)); });
    Q_EMIT started();
    if (!failures.isEmpty())
        Q_EMIT errorOccurred(failures.join(QLatin1Char('\n')));
    return {};
}

void AcquisitionEngine::stop()
{
    if (!thread_.joinable())
        return;
    stopRequested_ = true;
    thread_.join();
    running_ = false;
    Q_EMIT stopped();
}

double AcquisitionEngine::measuredRate(const QString& channelId) const
{
    std::lock_guard<std::mutex> lock(rateMutex_);
    for (const auto& entry : rates_)
        if (entry.first == channelId)
            return entry.second;
    return 0.0;
}

void AcquisitionEngine::run(std::vector<std::shared_ptr<ReaderState>> readers)
{
    using clock = std::chrono::steady_clock;
    constexpr size_t kBlock = 16384;
    std::vector<double> values(kBlock), times(kBlock);
    std::vector<int64_t> ticks(kBlock);
    auto rateStamp = clock::now();

    while (!stopRequested_)
    {
        bool gotData = false;
        for (auto& state : readers)
        {
            try
            {
                daq::SizeT available = state->reader.getAvailableCount();
                while (available > 0 && !stopRequested_)
                {
                    daq::SizeT count = std::min<daq::SizeT>(available, kBlock);
                    state->reader.readWithDomain(values.data(), ticks.data(), &count, 0);
                    if (count == 0)
                        break;
                    gotData = true;
                    if (!state->haveStart)
                    {
                        state->haveStart = true;
                        state->startTick = ticks[0];
                    }
                    for (daq::SizeT i = 0; i < count; ++i)
                    {
                        times[i] = static_cast<double>(ticks[i] - state->startTick) * state->resolution;
                        values[i] = state->channel->apply(values[i]);
                    }
                    publish(state->channel, times.data(), values.data(), count);
                    state->counted += count;
                    available = state->reader.getAvailableCount();
                }
            }
            catch (const std::exception& e)
            {
                Q_EMIT errorOccurred(QStringLiteral("%1: %2").arg(state->channel->name, QString::fromLocal8Bit(e.what())));
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
            }
        }

        const auto now = clock::now();
        const double elapsed = std::chrono::duration<double>(now - rateStamp).count();
        if (elapsed >= 1.0)
        {
            std::lock_guard<std::mutex> lock(rateMutex_);
            rates_.clear();
            for (auto& state : readers)
            {
                rates_.emplace_back(state->channel->id, static_cast<double>(state->counted) / elapsed);
                state->counted = 0;
            }
            rateStamp = now;
        }

        if (!gotData)
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    readers.clear();
}

}  // namespace daq_studio
