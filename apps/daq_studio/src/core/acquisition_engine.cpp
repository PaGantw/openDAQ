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
#include <QObject>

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
    // Channels of one device with the same tick resolution share their time origin, so they stay aligned.
    struct TimeOrigin
    {
        bool valid = false;
        int64_t tick = 0;
    };
    std::shared_ptr<TimeOrigin> origin;
    bool haveLast = false;
    int64_t lastTick = 0;    // after adding tickShift
    int64_t tickShift = 0;   // keeps time non-decreasing when the device clock jumps back
    int64_t step = 0;        // ticks between two samples, 0 = not a linear time axis (gaps cannot be detected)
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

// Ticks between two samples of a linear time axis, 0 when the time axis is not linear.
int64_t readStep(const daq::SignalPtr& signal)
{
    try
    {
        const auto descriptor = signal.getDomainSignal().getDescriptor();
        const auto rule = descriptor.getRule();
        if (rule.assigned() && rule.getType() == daq::DataRuleType::Linear)
            return static_cast<int64_t>(rule.getParameters().get("delta"));
    }
    catch (...)
    {
    }
    return 0;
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

void AcquisitionEngine::enqueue(const ChannelPtr& channel, const double* t, const double* v, size_t n)
{
    constexpr size_t kMaxQueuedSamples = 32u * 1024u * 1024u;  // ~512 MB of times + values in the worst case
    std::unique_lock<std::mutex> lock(queueMutex_);
    // Queue full: wait for the dispatcher (keeps the order of the blocks; the device buffers or drops meanwhile).
    spaceCv_.wait(lock, [&] { return queuedSamples_ + n <= kMaxQueuedSamples || queue_.empty() || stopRequested_; });
    queue_.push_back({channel, std::vector<double>(t, t + n), std::vector<double>(v, v + n)});
    queuedSamples_ += n;
    lock.unlock();
    queueCv_.notify_one();
}

void AcquisitionEngine::dispatchLoop()
{
    std::unique_lock<std::mutex> lock(queueMutex_);
    for (;;)
    {
        queueCv_.wait(lock, [this] { return !queue_.empty() || dispatchDone_; });
        if (queue_.empty())
            return;  // done and drained
        Block block = std::move(queue_.front());
        queue_.pop_front();
        queuedSamples_ -= block.t.size();
        spaceCv_.notify_all();
        lock.unlock();
        publish(block.channel, block.t.data(), block.v.data(), block.t.size());
        lock.lock();
    }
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
            // [learn:create-reader]
            auto state = std::make_shared<ReaderState>();
            state->channel = channel;
            state->reader = daq::StreamReaderBuilder()
                                .setSignal(channel->signal)
                                .setValueReadType(daq::SampleType::Float64)
                                .setDomainReadType(daq::SampleType::Int64)
                                .setSkipEvents(true)
                                .build();
            state->resolution = readResolution(channel->signal);
            state->step = readStep(channel->signal);
            // [/learn:create-reader]
            // "/openDAQDevice/Dev/<device>/..." identifies the device
            const QString device = channel->id.section(QLatin1Char('/'), 0, 3);
            for (const auto& other : readers)
                if (other->resolution == state->resolution && other->channel->id.section(QLatin1Char('/'), 0, 3) == device)
                    state->origin = other->origin;
            if (!state->origin)
                state->origin = std::make_shared<ReaderState::TimeOrigin>();
            channel->buffer->clear();
            channel->gapCount = 0;
            channel->lostSamples = 0;
            readers.push_back(state);
        }
        catch (const std::exception& e)
        {
            failures << QStringLiteral("%1: %2").arg(channel->name, QString::fromLocal8Bit(e.what()));
        }
    }

    if (readers.empty())
        return failures.isEmpty() ? QObject::tr("沒有可擷取的通道，請先在通道總表勾選要顯示的通道。") : failures.join(QLatin1Char('\n'));

    stopRequested_ = false;
    lastDataMs_ = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    running_ = true;
    dispatchDone_ = false;
    dispatchThread_ = std::thread([this] { dispatchLoop(); });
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
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
    }
    spaceCv_.notify_all();
    thread_.join();
    {
        std::lock_guard<std::mutex> lock(queueMutex_);
        dispatchDone_ = true;
    }
    queueCv_.notify_all();
    if (dispatchThread_.joinable())
        dispatchThread_.join();  // everything that was read is stored before stop() returns
    running_ = false;
    Q_EMIT stopped();
}

qint64 AcquisitionEngine::msSinceLastData() const
{
    if (!running_)
        return -1;
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    return std::max<qint64>(0, now - lastDataMs_.load());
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
                // [learn:read-loop]
                // Do not check getAvailableCount() first: it stays 0 while a domain gap event is at the
                // front of the queue, and only a read call removes that event.
                while (!stopRequested_)
                {
                    daq::SizeT count = kBlock;
                    const auto status = state->reader.readWithDomain(values.data(), ticks.data(), &count, 0);
                    if (status.assigned() && !status.getValid())
                    {
                        // The signal descriptor changed in an incompatible way; continue with a new reader.
                        state->reader = daq::StreamReaderFromExisting(state->reader, daq::SampleType::Float64, daq::SampleType::Int64);
                        state->resolution = readResolution(state->channel->signal);
                        state->step = readStep(state->channel->signal);
                    }
                    if (count == 0)
                    {
                        if (status.assigned() && status.getReadStatus() == daq::ReadStatus::Event)
                            continue;
                        break;
                    }
                    gotData = true;
                    auto& origin = *state->origin;
                    if (!origin.valid)
                    {
                        origin.valid = true;
                        origin.tick = ticks[0];
                    }
                    size_t kept = 0;
                    for (daq::SizeT i = 0; i < count; ++i)
                    {
                        int64_t tick = ticks[i] + state->tickShift;
                        if (state->haveLast && tick < state->lastTick)
                        {
                            state->tickShift += state->lastTick - tick;
                            tick = state->lastTick;
                        }
                        // Samples from before the common start of the device's channels are dropped.
                        if (tick < origin.tick)
                            continue;
                        // [learn:find-gaps]
                        if (state->haveLast && state->step > 0)
                        {
                            const int64_t missing = (tick - state->lastTick) / state->step - 1;
                            if (missing > 0)
                            {
                                state->channel->gapCount += 1;
                                state->channel->lostSamples += static_cast<uint64_t>(missing);
                                state->channel->buffer->addGap(static_cast<double>(state->lastTick - origin.tick) * state->resolution,
                                                               static_cast<double>(tick - origin.tick) * state->resolution);
                            }
                        }
                        // [/learn:find-gaps]
                        state->haveLast = true;
                        state->lastTick = tick;
                        times[kept] = static_cast<double>(tick - origin.tick) * state->resolution;
                        values[kept] = state->channel->apply(values[i]);
                        ++kept;
                    }
                    if (kept > 0)
                        enqueue(state->channel, times.data(), values.data(), kept);
                    state->counted += count;
                }
                // [/learn:read-loop]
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

        if (gotData)
            lastDataMs_ = std::chrono::duration_cast<std::chrono::milliseconds>(clock::now().time_since_epoch()).count();
        else
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }

    readers.clear();
}

}  // namespace daq_studio
