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

#include <QString>
#include <QStringList>

#include <cstdint>
#include <fstream>
#include <memory>
#include <vector>

namespace daq_studio
{

// Description of one recorded channel, copied when recording starts.
struct RecordChannelInfo
{
    QString name;
    QString unit;
    double sampleRate = 0.0;  // Hz, 0 = unknown
    double startOffset = 0.0;  // time of the first sample, seconds (negative with pre-trigger data)
};

// Writes recorded samples to one file format. Used from a single thread.
class RecordWriter
{
public:
    virtual ~RecordWriter() = default;
    // Creates the file(s). Returns an empty string on success, otherwise an error message.
    virtual QString open(const QString& pathWithoutExtension, const std::vector<RecordChannelInfo>& channels, double startUnixTime) = 0;
    // Appends n samples of one channel (t = seconds since the recording's time zero). All channels of the same
    // rate must deliver the same evenly spaced times; the recorder passes NaN where samples are missing.
    virtual void append(int channel, const double* t, const double* v, size_t n) = 0;
    virtual void close() = 0;
    // Optional description of the measurement (JSON text); formats that can hold it store it in the file.
    virtual void setInfo(const QString&) {}
    virtual QStringList files() const = 0;
    virtual qint64 bytesWritten() const = 0;
    virtual bool failed() const = 0;  // a write did not succeed, e.g. the disk is full
};

// CSV: channels with the same sample rate share one file (columns: time, ch1, ch2 ...);
// a channel with a different rate gets its own file. Decimal point is always ".".
class CsvWriter : public RecordWriter
{
public:
    ~CsvWriter() override { close(); }
    QString open(const QString& path, const std::vector<RecordChannelInfo>& channels, double startUnixTime) override;
    void append(int channel, const double* t, const double* v, size_t n) override;
    void close() override;
    QStringList files() const override { return files_; }
    qint64 bytesWritten() const override { return bytes_; }
    bool failed() const override { return failed_; }

private:
    struct Group
    {
        std::vector<int> channels;
        std::ofstream file;
        std::vector<double> times;                // time column (from the first channel of the group)
        std::vector<std::vector<double>> values;  // pending values per channel of the group
        size_t written = 0;
    };
    void flush(Group& group, bool all);

    std::vector<std::unique_ptr<Group>> groups_;
    std::vector<int> groupOfChannel_;
    std::vector<int> slotOfChannel_;
    QStringList files_;
    qint64 bytes_ = 0;
    bool failed_ = false;
};

// NI TDMS 2.0 file (opens in DIAdem, LabVIEW, Excel add-in, npTDMS ...). One group "Recording",
// one Float64 channel per recorded channel with waveform properties (wf_start_time, wf_increment).
class TdmsWriter : public RecordWriter
{
public:
    ~TdmsWriter() override { close(); }
    QString open(const QString& path, const std::vector<RecordChannelInfo>& channels, double startUnixTime) override;
    void append(int channel, const double* t, const double* v, size_t n) override;
    void close() override;
    QStringList files() const override { return files_; }
    qint64 bytesWritten() const override { return bytes_; }
    bool failed() const override { return failed_; }

private:
    void flushSegment();

    std::ofstream file_;
    std::vector<RecordChannelInfo> channels_;
    std::vector<std::vector<double>> pending_;
    bool firstSegment_ = true;
    double startTime_ = 0.0;
    QStringList files_;
    qint64 bytes_ = 0;
    bool failed_ = false;
};

}  // namespace daq_studio
