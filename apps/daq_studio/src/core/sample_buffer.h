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

#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <utility>
#include <vector>

namespace daq_studio
{

// Thread-safe ring buffer of (time, value) samples for one channel.
// Time is in seconds relative to the first sample of that channel and must be non-decreasing.
class SampleBuffer
{
public:
    explicit SampleBuffer(size_t capacity = 1 << 20);

    void setCapacity(size_t capacity);
    void clear();

    void append(const double* t, const double* v, size_t n);

    // Remembers that samples are missing between the times t0 and t1 (shown as a break in the plot).
    void addGap(double t0, double t1);
    std::vector<std::pair<double, double>> gaps(double tFrom, double tTo) const;

    size_t size() const;
    uint64_t totalCount() const;  // samples appended since the last clear()
    bool latest(double& t, double& v) const;
    bool oldestTime(double& t) const;
    // Linear interpolation at time t; false when t is outside the stored range.
    bool valueAt(double t, double& v) const;

    // Min/max envelope of the interval [tFrom, tTo] split into `bins` equal columns.
    // Empty columns have minV > maxV. Returns false when the buffer is empty.
    bool envelope(double tFrom, double tTo, int bins, std::vector<double>& minV, std::vector<double>& maxV) const;

    // Copies the samples inside [tFrom, tTo], keeping at most maxPoints by uniform striding.
    void copyRange(double tFrom, double tTo, std::vector<double>& t, std::vector<double>& v, size_t maxPoints = 0) const;

    struct Stats
    {
        size_t count = 0;
        double min = 0, max = 0, mean = 0, rms = 0, peakToPeak = 0;
    };
    Stats stats(double tFrom, double tTo) const;

private:
    size_t indexAt(size_t i) const { return (head_ + i) % cap_; }
    size_t lowerBound(double t) const;  // first logical index with time >= t

    mutable std::mutex mutex_;
    std::vector<double> t_, v_;
    std::deque<std::pair<double, double>> gaps_;
    size_t cap_ = 0;
    size_t head_ = 0;  // physical index of the oldest sample
    size_t size_ = 0;
    uint64_t total_ = 0;
};

}  // namespace daq_studio
