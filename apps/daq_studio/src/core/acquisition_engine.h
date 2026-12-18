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

#include <QObject>

#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "core/channel.h"

namespace daq_studio
{

// Receives every block of scaled samples. Called from the acquisition thread (or from the thread that
// calls AcquisitionEngine::publish), so implementations must be thread-safe and fast.
class SampleSink
{
public:
    virtual ~SampleSink() = default;
    virtual void onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n) = 0;
};

// Reads all enabled device channels on a worker thread, applies scaling, stores them in the channel buffers
// and forwards them to the registered sinks (recorder, math channels, alarms, ...).
class AcquisitionEngine : public QObject
{
    Q_OBJECT

public:
    explicit AcquisitionEngine(QObject* parent = nullptr);
    ~AcquisitionEngine() override;

    // Starts reading the given channels (device channels only; math channels are fed through publish()).
    // Returns an error text, empty on success.
    QString start(const std::vector<ChannelPtr>& deviceChannels);
    void stop();
    bool running() const { return running_.load(); }

    void addSink(SampleSink* sink);
    void removeSink(SampleSink* sink);

    // Stores a block in the channel buffer and forwards it to the sinks. Used by the reader thread and by
    // math channels; samples must already be scaled.
    void publish(const ChannelPtr& channel, const double* t, const double* v, size_t n);

    double measuredRate(const QString& channelId) const;  // samples/s over the last second

    // Milliseconds since the last block of samples arrived from a device (or since start()), -1 when not running.
    // A device that stays silent for seconds has lost its connection (cable pulled, device restarted).
    qint64 msSinceLastData() const;

Q_SIGNALS:
    void started();
    void stopped();
    void errorOccurred(const QString& message);

private:
    struct ReaderState;
    void run(std::vector<std::shared_ptr<ReaderState>> readers);

    std::atomic<bool> running_{false};
    std::atomic<bool> stopRequested_{false};
    std::atomic<qint64> lastDataMs_{0};  // steady clock, milliseconds
    std::thread thread_;

    // The reader thread only reads from the device and queues the blocks; a second thread stores them and calls the
    // sinks. A slow sink (disk write, UI holding a buffer lock) then cannot stall reading, which would make the
    // device drop data.
    struct Block
    {
        ChannelPtr channel;
        std::vector<double> t, v;
    };
    void dispatchLoop();
    void enqueue(const ChannelPtr& channel, const double* t, const double* v, size_t n);
    std::thread dispatchThread_;
    std::mutex queueMutex_;
    std::condition_variable queueCv_;
    std::condition_variable spaceCv_;
    std::deque<Block> queue_;
    size_t queuedSamples_ = 0;
    bool dispatchDone_ = false;

    mutable std::mutex sinkMutex_;
    std::vector<SampleSink*> sinks_;

    mutable std::mutex rateMutex_;
    std::vector<std::pair<QString, double>> rates_;
};

}  // namespace daq_studio
