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
#include <QString>
#include <QStringList>

#include <atomic>
#include <chrono>
#include <limits>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

#include "core/acquisition_engine.h"
#include "core/record_writers.h"

namespace daq_studio
{

struct RecordSettings
{
    QString folder;
    QString baseName = QStringLiteral("recording");
    bool csv = true;
    bool tdms = false;
    bool hdf5 = false;

    double maxSeconds = 0.0;  // 0 = until stopped
    qint64 maxBytes = 0;      // 0 = unlimited (per format)

    // Long recordings: start a new file (..._part002) every splitSeconds / splitBytes (0 = off). The parts are
    // cut at the same time for all channels, so no sample is lost between them.
    double splitSeconds = 0.0;
    qint64 splitBytes = 0;
    // Stop with a message when the free space of the folder's drive falls below this (0 = do not check).
    qint64 minFreeBytes = 0;
    // Write <name>_info.json (device, channels, scaling, settings) next to the data; HDF5 files also hold it inside.
    bool writeInfo = true;

    // Triggered recording: wait for the trigger, keep preSeconds before and record postSeconds after it.
    bool triggered = false;
    QString triggerChannelId;
    double triggerLevel = 0.0;
    enum class Edge { Rising, Falling, Either } edge = Edge::Rising;
    double preSeconds = 0.0;
    double postSeconds = 1.0;
};

// Records the samples that the acquisition engine publishes. Register it with engine.addSink().
class Recorder : public QObject, public SampleSink
{
    Q_OBJECT

public:
    enum class State { Idle, Armed, Recording };

    explicit Recorder(QObject* parent = nullptr);
    ~Recorder() override;

    // Returns an empty string on success, otherwise a readable error.
    QString start(const std::vector<ChannelPtr>& channels, const RecordSettings& settings);
    void stop();

    State state() const { return state_.load(); }
    double recordedSeconds() const { return recordedSeconds_.load(); }
    qint64 bytesWritten() const { return bytes_.load(); }
    // Samples that were missing in the data and are marked as empty in the file (all channels together).
    quint64 missingSamples() const { return missing_.load(); }

    void onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n) override;

Q_SIGNALS:
    void stateChanged();
    void finished(const QStringList& files);
    void errorOccurred(const QString& message);

private:
    struct Pre
    {
        std::deque<double> t, v;
    };
    struct Grid
    {
        bool started = false;
        double lastT = 0.0;
    };
    // One set of files (one per format). With splitting, the old part stays open until every channel has passed
    // its end time while the next part already receives the later samples.
    struct Part
    {
        std::vector<std::unique_ptr<RecordWriter>> writers;
        std::vector<Grid> grid;
        std::vector<char> passed;
        double baseT = 0.0;  // relative time of the first sample in the files
        double endT = std::numeric_limits<double>::infinity();
        qint64 bytes() const;
    };
    QString openPart(double baseT);
    void closeAll();
    QString infoJson(double startUnix) const;
    void routeSamples(int idx, const double* t, const double* v, size_t n);
    void closeFinishedParts();
    // Writes samples on the channel's even time grid: empty values (NaN) replace missing samples, so the
    // channels stay aligned with each other and the time stays correct in formats without a time column.
    void writeSamples(Part& part, int idx, const double* t, const double* v, size_t n);
    bool checkErrors();  // stops the recording and returns true when it cannot continue
    void finishLocked();

    mutable std::mutex mutex_;
    std::atomic<State> state_{State::Idle};
    std::atomic<double> recordedSeconds_{0.0};
    std::atomic<qint64> bytes_{0};
    std::atomic<quint64> missing_{0};

    RecordSettings settings_;
    std::vector<ChannelPtr> channels_;
    std::map<const Channel*, int> indexOf_;
    std::deque<Part> parts_;
    qint64 closedBytes_ = 0;
    int partNumber_ = 0;
    double latestRel_ = 0.0;
    std::chrono::steady_clock::time_point lastSpaceCheck_;
    std::vector<Pre> pre_;
    std::vector<double> lastT_;
    std::vector<bool> reachedLimit_;
    double baseT_ = 0.0;  // relative time of the first sample in the file
    bool gapTooLong_ = false;
    bool splitFailed_ = false;
    QString basePath_;
    QStringList files_;

    double t0_ = 0.0;         // time of the first recorded sample (manual) or of the trigger
    bool haveT0_ = false;
    double triggerT_ = 0.0;
    bool havePrev_ = false;
    double prevTriggerValue_ = 0.0;
    int triggerIndex_ = -1;
};

}  // namespace daq_studio
