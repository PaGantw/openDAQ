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

#include <QWidget>

#include <vector>

#include "core/channel.h"

class QLabel;
class QTableWidget;

namespace daq_studio
{

class YtPlotWidget;

// Shows a recorded file (CSV or TDMS): waveform with zoom and pan, two cursors and the statistics
// (min, max, mean, RMS, peak-to-peak) of the segment between the cursors - or of the visible range.
class PlaybackPage : public QWidget
{
    Q_OBJECT

public:
    explicit PlaybackPage(QWidget* parent = nullptr);

    // Returns an empty string on success, otherwise a readable error.
    QString load(const QString& path);
    // Writes the samples between two times to a CSV file; empty fields mark missing samples.
    QString writeSegment(const QString& target, double from, double to) const;
    QString path() const { return path_; }
    QString title() const;

    // Statistics rows for the current cursors / view, used by the table and by tests.
    struct Row
    {
        QString name, unit;
        double a = 0, b = 0, min = 0, max = 0, mean = 0, rms = 0, pp = 0;
        bool hasA = false, hasB = false;
        size_t count = 0;
        size_t gapCount = 0;     // missing-data intervals in the range
        double gapSeconds = 0.0; // total duration of the missing data in the range
    };
    std::vector<Row> rows() const;
    YtPlotWidget* plot() const { return plot_; }

private Q_SLOTS:
    void updateTable();
    void exportSegment();
    void fit();

private:
    QString path_;
    std::vector<ChannelPtr> channels_;
    YtPlotWidget* plot_ = nullptr;
    QTableWidget* table_ = nullptr;
    QLabel* info_ = nullptr;
    QLabel* segment_ = nullptr;
};

}  // namespace daq_studio
