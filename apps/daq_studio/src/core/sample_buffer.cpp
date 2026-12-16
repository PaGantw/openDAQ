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

#include "core/sample_buffer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace daq_studio
{

SampleBuffer::SampleBuffer(size_t capacity)
{
    setCapacity(capacity);
}

void SampleBuffer::setCapacity(size_t capacity)
{
    std::lock_guard<std::mutex> lock(mutex_);
    cap_ = std::max<size_t>(capacity, 16);
    t_.assign(cap_, 0.0);
    v_.assign(cap_, 0.0);
    head_ = size_ = 0;
    total_ = 0;
    gaps_.clear();
}

void SampleBuffer::clear()
{
    std::lock_guard<std::mutex> lock(mutex_);
    head_ = size_ = 0;
    total_ = 0;
    gaps_.clear();
}

void SampleBuffer::append(const double* t, const double* v, size_t n)
{
    std::lock_guard<std::mutex> lock(mutex_);
    for (size_t i = 0; i < n; ++i)
    {
        size_t pos;
        if (size_ < cap_)
        {
            pos = (head_ + size_) % cap_;
            ++size_;
        }
        else
        {
            pos = head_;
            head_ = (head_ + 1) % cap_;
        }
        t_[pos] = t[i];
        v_[pos] = v[i];
    }
    total_ += n;
}

void SampleBuffer::addGap(double t0, double t1)
{
    constexpr size_t kMaxGaps = 10000;
    std::lock_guard<std::mutex> lock(mutex_);
    gaps_.emplace_back(t0, t1);
    if (gaps_.size() > kMaxGaps)
        gaps_.pop_front();
}

std::vector<std::pair<double, double>> SampleBuffer::gaps(double tFrom, double tTo) const
{
    std::vector<std::pair<double, double>> result;
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& gap : gaps_)
        if (gap.second >= tFrom && gap.first <= tTo)
            result.push_back(gap);
    return result;
}

size_t SampleBuffer::size() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return size_;
}

uint64_t SampleBuffer::totalCount() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return total_;
}

bool SampleBuffer::latest(double& t, double& v) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == 0)
        return false;
    const size_t pos = indexAt(size_ - 1);
    t = t_[pos];
    v = v_[pos];
    return true;
}

bool SampleBuffer::oldestTime(double& t) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == 0)
        return false;
    t = t_[indexAt(0)];
    return true;
}

bool SampleBuffer::valueAt(double t, double& v) const
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == 0)
        return false;
    const size_t i = lowerBound(t);
    if (i >= size_)
        return false;
    const size_t p1 = indexAt(i);
    if (i == 0)
    {
        if (t_[p1] > t)
            return false;
        v = v_[p1];
        return true;
    }
    const size_t p0 = indexAt(i - 1);
    const double dt = t_[p1] - t_[p0];
    v = dt > 0.0 ? v_[p0] + (v_[p1] - v_[p0]) * (t - t_[p0]) / dt : v_[p1];
    return true;
}

size_t SampleBuffer::lowerBound(double t) const
{
    size_t lo = 0, hi = size_;
    while (lo < hi)
    {
        const size_t mid = (lo + hi) / 2;
        if (t_[indexAt(mid)] < t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// [learn:envelope]
bool SampleBuffer::envelope(double tFrom, double tTo, int bins, std::vector<double>& minV, std::vector<double>& maxV) const
{
    const double inf = std::numeric_limits<double>::infinity();
    minV.assign(bins, inf);
    maxV.assign(bins, -inf);
    if (bins <= 0 || tTo <= tFrom)
        return false;

    std::lock_guard<std::mutex> lock(mutex_);
    if (size_ == 0)
        return false;

    const size_t first = lowerBound(tFrom);
    const size_t last = std::min(lowerBound(tTo) + 1, size_);
    if (first >= last)
        return false;

    // Limit the work per repaint: look at no more than ~64 samples per column.
    const size_t budget = static_cast<size_t>(bins) * 64;
    const size_t stride = std::max<size_t>(1, (last - first) / budget);
    const double scale = bins / (tTo - tFrom);

    for (size_t i = first; i < last; i += stride)
    {
        const size_t pos = indexAt(i);
        int bin = static_cast<int>((t_[pos] - tFrom) * scale);
        if (bin < 0 || bin >= bins)
            continue;
        const double v = v_[pos];
        if (v < minV[bin])
            minV[bin] = v;
        if (v > maxV[bin])
            maxV[bin] = v;
    }
    return true;
}
// [/learn:envelope]

void SampleBuffer::copyRange(double tFrom, double tTo, std::vector<double>& t, std::vector<double>& v, size_t maxPoints) const
{
    t.clear();
    v.clear();
    std::lock_guard<std::mutex> lock(mutex_);
    const size_t first = lowerBound(tFrom);
    const size_t last = std::min(lowerBound(tTo) + 1, size_);
    if (first >= last)
        return;
    const size_t n = last - first;
    const size_t stride = (maxPoints > 0 && n > maxPoints) ? (n + maxPoints - 1) / maxPoints : 1;
    t.reserve(n / stride + 1);
    v.reserve(n / stride + 1);
    for (size_t i = first; i < last; i += stride)
    {
        const size_t pos = indexAt(i);
        t.push_back(t_[pos]);
        v.push_back(v_[pos]);
    }
}

// [learn:statistics]
SampleBuffer::Stats SampleBuffer::stats(double tFrom, double tTo) const
{
    Stats s;
    std::lock_guard<std::mutex> lock(mutex_);
    const size_t first = lowerBound(tFrom);
    const size_t last = std::min(lowerBound(tTo) + 1, size_);
    if (first >= last)
        return s;
    double mn = std::numeric_limits<double>::infinity(), mx = -mn, sum = 0, sumSq = 0;
    for (size_t i = first; i < last; ++i)
    {
        const double x = v_[indexAt(i)];
        mn = std::min(mn, x);
        mx = std::max(mx, x);
        sum += x;
        sumSq += x * x;
    }
    s.count = last - first;
    s.min = mn;
    s.max = mx;
    s.mean = sum / s.count;
    s.rms = std::sqrt(sumSq / s.count);
    s.peakToPeak = mx - mn;
    return s;
}
// [/learn:statistics]

}  // namespace daq_studio
