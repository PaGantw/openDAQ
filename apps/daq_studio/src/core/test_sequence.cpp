#include "core/test_sequence.h"

#include <QMetaType>

#include "core/channel_registry.h"

namespace daq_studio
{

namespace
{
const char* typeName(SequenceStep::Type t)
{
    switch (t)
    {
        case SequenceStep::Type::Wait: return "wait";
        case SequenceStep::Type::CheckRange: return "check_range";
        case SequenceStep::Type::CheckMean: return "check_mean";
        case SequenceStep::Type::Record: return "record";
    }
    return "wait";
}
}  // namespace

QJsonObject SequenceStep::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("type")] = QString::fromLatin1(typeName(type));
    o[QStringLiteral("channel")] = channelId;
    o[QStringLiteral("min")] = min;
    o[QStringLiteral("max")] = max;
    o[QStringLiteral("seconds")] = seconds;
    return o;
}

SequenceStep SequenceStep::fromJson(const QJsonObject& o)
{
    SequenceStep s;
    const QString t = o[QStringLiteral("type")].toString();
    s.type = t == QLatin1String("check_range") ? Type::CheckRange : t == QLatin1String("check_mean") ? Type::CheckMean : t == QLatin1String("record") ? Type::Record : Type::Wait;
    s.channelId = o[QStringLiteral("channel")].toString();
    s.min = o[QStringLiteral("min")].toDouble();
    s.max = o[QStringLiteral("max")].toDouble();
    s.seconds = o[QStringLiteral("seconds")].toDouble(1.0);
    return s;
}

QString SequenceStep::describe(const ChannelRegistry* registry) const
{
    QString channel = channelId;
    if (registry)
        if (const auto c = registry->find(channelId))
            channel = c->name;
    switch (type)
    {
        case Type::Wait: return QObject::tr("等待 %1 秒").arg(seconds);
        case Type::CheckRange: return QObject::tr("%1 在 %2 秒內都要介於 %3 ~ %4").arg(channel).arg(seconds).arg(min).arg(max);
        case Type::CheckMean: return QObject::tr("%1 在 %2 秒內的平均值要介於 %3 ~ %4").arg(channel).arg(seconds).arg(min).arg(max);
        case Type::Record: return QObject::tr("錄製 %1 秒").arg(seconds);
    }
    return {};
}

SequenceRunner::SequenceRunner(ChannelRegistry& registry, QObject* parent)
    : QObject(parent)
    , registry_(registry)
{
    qRegisterMetaType<StepResult>("daq_studio::StepResult");
    timer_.setInterval(50);
    connect(&timer_, &QTimer::timeout, this, &SequenceRunner::tick);
}

void SequenceRunner::setRecordHooks(std::function<QString()> start, std::function<void()> stop)
{
    startRecording_ = std::move(start);
    stopRecording_ = std::move(stop);
}

bool SequenceRunner::allPassed() const
{
    for (const auto& r : results_)
        if (!r.passed)
            return false;
    return true;
}

void SequenceRunner::start(const std::vector<SequenceStep>& steps)
{
    stop();
    steps_ = steps;
    results_.clear();
    current_ = -1;
    running_ = true;
    beginStep();
    timer_.start();
}

void SequenceRunner::stop()
{
    if (!running_)
        return;
    timer_.stop();
    if (recording_ && stopRecording_)
        stopRecording_();
    recording_ = false;
    running_ = false;
    Q_EMIT finished(false);
}

void SequenceRunner::beginStep()
{
    ++current_;
    if (current_ >= static_cast<int>(steps_.size()))
    {
        timer_.stop();
        running_ = false;
        Q_EMIT finished(allPassed());
        return;
    }
    stepTimer_.start();
    Q_EMIT stepStarted(current_);
    const auto& step = steps_[static_cast<size_t>(current_)];
    if (step.type == SequenceStep::Type::Record)
    {
        const QString error = startRecording_ ? startRecording_() : QObject::tr("沒有錄製功能");
        if (!error.isEmpty())
        {
            StepResult r;
            r.text = step.describe(&registry_);
            r.passed = false;
            r.detail = error;
            endStep(r);
            return;
        }
        recording_ = true;
    }
}

void SequenceRunner::endStep(StepResult result)
{
    results_.push_back(result);
    Q_EMIT stepFinished(current_, result);
    beginStep();
}

void SequenceRunner::tick()
{
    if (!running_ || current_ < 0 || current_ >= static_cast<int>(steps_.size()))
        return;
    const auto& step = steps_[static_cast<size_t>(current_)];
    if (stepTimer_.elapsed() < static_cast<qint64>(step.seconds * 1000.0))
        return;

    StepResult r;
    r.text = step.describe(&registry_);
    switch (step.type)
    {
        case SequenceStep::Type::Wait:
            r.detail = QObject::tr("完成");
            break;
        case SequenceStep::Type::Record:
            if (stopRecording_)
                stopRecording_();
            recording_ = false;
            r.detail = QObject::tr("錄製完成");
            break;
        case SequenceStep::Type::CheckRange:
        case SequenceStep::Type::CheckMean:
        {
            const auto channel = registry_.find(step.channelId);
            double tEnd = 0.0, v = 0.0;
            if (!channel || !channel->buffer->latest(tEnd, v))
            {
                r.passed = false;
                r.detail = channel ? QObject::tr("沒有資料（請先開始擷取）") : QObject::tr("找不到通道");
                break;
            }
            const auto s = channel->buffer->stats(tEnd - step.seconds, tEnd);
            if (s.count == 0)
            {
                r.passed = false;
                r.detail = QObject::tr("這段時間內沒有資料");
                break;
            }
            if (step.type == SequenceStep::Type::CheckRange)
            {
                r.passed = s.min >= step.min && s.max <= step.max;
                r.detail = QObject::tr("最小 %1，最大 %2 %3").arg(s.min, 0, 'g', 6).arg(s.max, 0, 'g', 6).arg(channel->unit);
            }
            else
            {
                r.passed = s.mean >= step.min && s.mean <= step.max;
                r.detail = QObject::tr("平均 %1 %2").arg(s.mean, 0, 'g', 6).arg(channel->unit);
            }
            break;
        }
    }
    endStep(r);
}

}  // namespace daq_studio
