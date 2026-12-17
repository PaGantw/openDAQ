#include "core/recorder.h"
#include "core/hdf5_io.h"

#include <limits>

#include <cmath>

#include <QDateTime>
#include <QDir>

#include <algorithm>

namespace daq_studio
{

namespace
{
// channels are delivered chunk by chunk, so keep a little more than preSeconds and cut exactly at the trigger
constexpr double MaxGapSeconds = 60.0;  // a longer interruption ends the recording
constexpr double PreMargin = 1.0;
}  // namespace

Recorder::Recorder(QObject* parent)
    : QObject(parent)
{
}

Recorder::~Recorder()
{
    std::lock_guard<std::mutex> lock(mutex_);
    closeWriters();
}

QString Recorder::start(const std::vector<ChannelPtr>& channels, const RecordSettings& settings)
{
    std::lock_guard<std::mutex> lock(mutex_);
    if (state_ != State::Idle)
        return QStringLiteral("已在錄製中");
    if (channels.empty())
        return QStringLiteral("沒有可錄製的通道");
    if (!settings.csv && !settings.tdms && !settings.hdf5)
        return QStringLiteral("請至少選擇一種檔案格式");
    if (settings.folder.isEmpty() || !QDir().mkpath(settings.folder))
        return QStringLiteral("無法使用錄製資料夾：%1").arg(settings.folder);

    settings_ = settings;
    channels_ = channels;
    indexOf_.clear();
    for (size_t i = 0; i < channels_.size(); ++i)
        indexOf_[channels_[i].get()] = static_cast<int>(i);
    pre_.assign(channels_.size(), {});
    lastT_.assign(channels_.size(), 0.0);
    files_.clear();
    haveT0_ = false;
    havePrev_ = false;
    triggerIndex_ = -1;
    reachedLimit_.assign(channels_.size(), false);
    recordedSeconds_ = 0.0;
    bytes_ = 0;
    missing_ = 0;
    grid_.assign(channels_.size(), {});
    baseT_ = 0.0;
    gapTooLong_ = false;

    basePath_ = QDir(settings.folder).filePath(settings.baseName + QLatin1Char('_') + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));

    if (settings.triggered)
    {
        for (size_t i = 0; i < channels_.size(); ++i)
            if (channels_[i]->id == settings.triggerChannelId)
                triggerIndex_ = static_cast<int>(i);
        if (triggerIndex_ < 0)
            return QStringLiteral("觸發通道不在錄製清單中");
        state_ = State::Armed;
    }
    else
    {
        const QString error = openWriters();
        if (!error.isEmpty())
            return error;
        state_ = State::Recording;
    }
    Q_EMIT stateChanged();
    return {};
}

void Recorder::stop()
{
    std::lock_guard<std::mutex> lock(mutex_);
    finishLocked();
}

QString Recorder::openWriters()
{
    std::vector<RecordChannelInfo> infos;
    for (const auto& c : channels_)
        infos.push_back({c->name, c->unit, c->sampleRate, baseT_});
    const double startUnix = static_cast<double>(QDateTime::currentMSecsSinceEpoch()) / 1000.0;

    writers_.clear();
    if (settings_.csv)
        writers_.push_back(std::make_unique<CsvWriter>());
    if (settings_.tdms)
        writers_.push_back(std::make_unique<TdmsWriter>());
    if (settings_.hdf5)
    {
        auto h5 = makeHdf5Writer();
        if (!h5)
        {
            writers_.clear();
            return QStringLiteral("這個版本不支援 HDF5");
        }
        writers_.push_back(std::move(h5));
    }
    for (auto& w : writers_)
    {
        const QString error = w->open(basePath_, infos, startUnix);
        if (!error.isEmpty())
        {
            writers_.clear();
            return error;
        }
        files_ << w->files();
    }
    return {};
}

void Recorder::closeWriters()
{
    for (auto& w : writers_)
        w->close();
    writers_.clear();
}

void Recorder::writeSamples(int idx, const double* t, const double* v, size_t n)
{
    auto& grid = grid_[static_cast<size_t>(idx)];
    const double rate = channels_[static_cast<size_t>(idx)]->sampleRate;
    if (rate <= 0.0)
    {
        for (auto& w : writers_)
            w->append(idx, t, v, n);
        return;
    }

    const auto flush = [&](size_t from, size_t to)
    {
        if (to > from)
            for (auto& w : writers_)
                w->append(idx, t + from, v + from, to - from);
    };
    size_t from = 0;  // start of the part that is not written yet
    for (size_t i = 0; i < n && !gapTooLong_; ++i)
    {
        const double previous = grid.started ? grid.lastT : baseT_ - 1.0 / rate;
        const double steps = std::round((t[i] - previous) * rate);
        if (steps < 1.0 && (!grid.started || t[i] <= previous))
        {
            // before the start of the file, or a second sample at the same time
            flush(from, i);
            from = i + 1;
            continue;
        }
        if (steps > 1.0)
        {
            flush(from, i);
            from = i;
            if (steps > MaxGapSeconds * rate)
            {
                gapTooLong_ = true;
                return;
            }
            const size_t count = static_cast<size_t>(steps) - 1;
            std::vector<double> times(count);
            const std::vector<double> empty(count, std::numeric_limits<double>::quiet_NaN());
            for (size_t k = 0; k < count; ++k)
                times[k] = previous + static_cast<double>(k + 1) / rate;
            for (auto& w : writers_)
                w->append(idx, times.data(), empty.data(), count);
            if (grid.started)  // channels that begin a little later than the first one have no gap
                missing_ += count;
        }
        grid.started = true;
        grid.lastT = t[i];
    }
    flush(from, n);
}

bool Recorder::checkErrors()
{
    const bool failed = std::any_of(writers_.begin(), writers_.end(), [](const auto& w) { return w->failed(); });
    if (!failed && !gapTooLong_)
        return false;
    Q_EMIT errorOccurred(failed ? QStringLiteral("寫入檔案失敗，可能是磁碟空間不足，已停止錄製")
                                : QStringLiteral("資料中斷超過 %1 秒，已停止錄製").arg(MaxGapSeconds));
    finishLocked();
    return true;
}

void Recorder::finishLocked()
{
    if (state_ == State::Idle)
        return;
    const bool wasRecording = state_ == State::Recording;
    closeWriters();
    state_ = State::Idle;
    const QStringList files = wasRecording ? files_ : QStringList{};
    Q_EMIT stateChanged();
    if (wasRecording)
        Q_EMIT finished(files);
}

void Recorder::onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n)
{
    if (n == 0 || state_ == State::Idle)
        return;
    std::lock_guard<std::mutex> lock(mutex_);
    const auto it = indexOf_.find(channel.get());
    if (it == indexOf_.end() || state_ == State::Idle)
        return;
    const int idx = it->second;
    lastT_[static_cast<size_t>(idx)] = t[n - 1];

    if (state_ == State::Armed)
    {
        // keep the most recent preSeconds of every channel
        auto& pre = pre_[static_cast<size_t>(idx)];
        size_t firstNew = 0;
        size_t triggerAt = n;  // index of the first sample after the trigger crossing
        if (idx == triggerIndex_)
        {
            double prev = prevTriggerValue_;
            bool have = havePrev_;
            for (size_t i = 0; i < n; ++i)
            {
                const bool rising = have && prev < settings_.triggerLevel && v[i] >= settings_.triggerLevel;
                const bool falling = have && prev > settings_.triggerLevel && v[i] <= settings_.triggerLevel;
                if ((rising && settings_.edge != RecordSettings::Edge::Falling) || (falling && settings_.edge != RecordSettings::Edge::Rising))
                {
                    triggerAt = i;
                    break;
                }
                prev = v[i];
                have = true;
            }
            prevTriggerValue_ = v[n - 1];
            havePrev_ = true;
        }
        if (triggerAt == n)
        {
            for (size_t i = firstNew; i < n; ++i)
            {
                pre.t.push_back(t[i]);
                pre.v.push_back(v[i]);
            }
            while (!pre.t.empty() && t[n - 1] - pre.t.front() > settings_.preSeconds + PreMargin)
            {
                pre.t.pop_front();
                pre.v.pop_front();
            }
            return;
        }

        // Triggered: open the files, write what was buffered before the trigger, then continue recording.
        triggerT_ = t[triggerAt];
        t0_ = triggerT_;
        haveT0_ = true;
        // the file starts at the earliest buffered sample inside the pre-trigger time
        baseT_ = triggerAt > 0 ? std::max(t[0] - t0_, -settings_.preSeconds) : 0.0;
        for (const auto& p : pre_)
            for (const double time : p.t)
                if (triggerT_ - time <= settings_.preSeconds)
                {
                    baseT_ = std::min(baseT_, time - t0_);
                    break;
                }
        const QString error = openWriters();
        if (!error.isEmpty())
        {
            state_ = State::Idle;
            Q_EMIT errorOccurred(error);
            Q_EMIT stateChanged();
            return;
        }
        state_ = State::Recording;
        Q_EMIT stateChanged();
        for (size_t c = 0; c < channels_.size(); ++c)
        {
            auto& p = pre_[c];
            // samples of the trigger channel that arrived before the crossing in this chunk
            if (static_cast<int>(c) == triggerIndex_)
            {
                for (size_t i = 0; i < triggerAt; ++i)
                {
                    p.t.push_back(t[i]);
                    p.v.push_back(v[i]);
                }
            }
            std::vector<double> tt, vv;
            for (size_t i = 0; i < p.t.size(); ++i)
            {
                if (triggerT_ - p.t[i] <= settings_.preSeconds)
                {
                    tt.push_back(p.t[i] - t0_);
                    vv.push_back(p.v[i]);
                }
            }
            if (!tt.empty())
                writeSamples(static_cast<int>(c), tt.data(), vv.data(), tt.size());
            p.t.clear();
            p.v.clear();
        }
        // the rest of this chunk (from the trigger sample on) is handled below
        std::vector<double> tt(n - triggerAt);
        for (size_t i = triggerAt; i < n; ++i)
            tt[i - triggerAt] = t[i] - t0_;
        writeSamples(idx, tt.data(), v + triggerAt, n - triggerAt);
        recordedSeconds_ = t[n - 1] - t0_;
        checkErrors();
        return;
    }

    // Recording
    if (!haveT0_)
    {
        t0_ = t[0];
        haveT0_ = true;
    }
    std::vector<double> rel(n);
    for (size_t i = 0; i < n; ++i)
        rel[i] = t[i] - t0_;

    // Same time window for every channel: stop when all channels have delivered the end of it.
    const double limit = settings_.triggered ? settings_.postSeconds : settings_.maxSeconds;
    size_t count = n;
    bool done = false;
    if (limit > 0.0)
    {
        count = static_cast<size_t>(std::upper_bound(rel.begin(), rel.end(), limit) - rel.begin());
        if (rel[n - 1] >= limit)
            reachedLimit_[static_cast<size_t>(idx)] = true;
        done = std::all_of(reachedLimit_.begin(), reachedLimit_.end(), [](bool b) { return b; });
    }
    writeSamples(idx, rel.data(), v, count);
    if (checkErrors())
        return;
    recordedSeconds_ = std::max(recordedSeconds_.load(), rel[count ? count - 1 : 0]);

    qint64 bytes = 0;
    for (auto& w : writers_)
        bytes = std::max(bytes, w->bytesWritten());
    bytes_ = bytes;
    if (settings_.maxBytes > 0 && bytes >= settings_.maxBytes)
        done = true;
    if (done)
        finishLocked();
}

}  // namespace daq_studio
