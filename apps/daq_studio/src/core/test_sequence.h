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

#include <QElapsedTimer>
#include <QJsonObject>
#include <QObject>
#include <QString>
#include <QTimer>

#include <functional>
#include <vector>

namespace daq_studio
{

class ChannelRegistry;

// One step of an automated test sequence.
struct SequenceStep
{
    enum class Type
    {
        Wait,       // wait `seconds`
        CheckRange, // wait `seconds`, then all samples of the last `seconds` must be inside [min, max]
        CheckMean,  // wait `seconds`, then the mean of the last `seconds` must be inside [min, max]
        Record,     // record to file for `seconds`
    };
    Type type = Type::Wait;
    QString channelId;
    double min = 0.0;
    double max = 0.0;
    double seconds = 1.0;

    QJsonObject toJson() const;
    static SequenceStep fromJson(const QJsonObject& json);
    QString describe(const ChannelRegistry* registry) const;
};

struct StepResult
{
    QString text;    // what the step did
    bool passed = true;
    QString detail;  // measured values, reason for failing
};

// Runs a list of steps one after the other. Needs running acquisition for the check steps.
class SequenceRunner : public QObject
{
    Q_OBJECT

public:
    explicit SequenceRunner(ChannelRegistry& registry, QObject* parent = nullptr);

    // Record step: start returns an error text (empty = ok), stop ends the recording.
    void setRecordHooks(std::function<QString()> start, std::function<void()> stop);

    void start(const std::vector<SequenceStep>& steps);
    void stop();
    bool running() const { return running_; }
    const std::vector<StepResult>& results() const { return results_; }
    bool allPassed() const;

Q_SIGNALS:
    void stepStarted(int index);
    void stepFinished(int index, const StepResult& result);
    void finished(bool allPassed);

private:
    void tick();
    void beginStep();
    void endStep(StepResult result);

    ChannelRegistry& registry_;
    std::function<QString()> startRecording_;
    std::function<void()> stopRecording_;
    std::vector<SequenceStep> steps_;
    std::vector<StepResult> results_;
    QTimer timer_;
    QElapsedTimer stepTimer_;
    int current_ = -1;
    bool running_ = false;
    bool recording_ = false;
};

}  // namespace daq_studio
