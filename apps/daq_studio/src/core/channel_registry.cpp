#include "core/channel_registry.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

#include <algorithm>

namespace daq_studio
{

ChannelRegistry::ChannelRegistry(QObject* parent)
    : QObject(parent)
{
}

QColor ChannelRegistry::nextColor()
{
    static const char* palette[] = {"#1f77b4", "#d62728", "#2ca02c", "#ff7f0e", "#9467bd", "#8c564b", "#e377c2", "#17becf",
                                    "#bcbd22", "#7f7f7f", "#393b79", "#ad494a"};
    return QColor(QLatin1String(palette[colorIndex_++ % 12]));
}

std::vector<ChannelPtr> ChannelRegistry::enabledChannels() const
{
    std::vector<ChannelPtr> result;
    for (const auto& c : channels_)
        if (c->enabled)
            result.push_back(c);
    return result;
}

std::vector<ChannelPtr> ChannelRegistry::deviceChannels() const
{
    std::vector<ChannelPtr> result;
    for (const auto& c : channels_)
        if (c->enabled && !c->isMath)
            result.push_back(c);
    return result;
}

ChannelPtr ChannelRegistry::find(const QString& id) const
{
    for (const auto& c : channels_)
        if (c->id == id)
            return c;
    return nullptr;
}

void ChannelRegistry::refresh(const QVector<DeviceSnapshot>& devices, int maxAutoEnabled)
{
    QSet<QString> present;
    int enabledCount = 0;
    for (const auto& c : channels_)
        if (c->enabled && !c->isMath)
            ++enabledCount;

    for (const auto& device : devices)
    {
        for (const auto& group : device.groups)
        {
            for (const auto& signal : group.signalList)
            {
                if (signal.isDomainSignal || !signal.isNumeric)
                    continue;
                present.insert(signal.globalId);
                auto channel = find(signal.globalId);
                if (!channel)
                {
                    channel = std::make_shared<Channel>();
                    channel->id = signal.globalId;
                    channel->name = signal.name;
                    channel->color = nextColor();
                    if (enabledCount < maxAutoEnabled)
                    {
                        channel->enabled = true;
                        ++enabledCount;
                    }
                    channels_.push_back(channel);
                }
                channel->deviceName = device.name;
                channel->groupName = group.name;
                channel->unit = signal.unit;
                channel->sampleRate = signal.sampleRate;
                channel->signal = signal.signal;
                // A rate-dependent buffer: keep about two minutes of data (at least 64k samples, at most 8M).
                if (signal.sampleRate > 0.0)
                {
                    const size_t wanted = static_cast<size_t>(std::clamp(signal.sampleRate * 120.0, 65536.0, 8388608.0));
                    if (channel->buffer->size() == 0 && channel->buffer->totalCount() == 0)
                        channel->buffer->setCapacity(wanted);
                }
            }
        }
    }

    // Drop device channels whose signal disappeared (device removed)
    channels_.erase(std::remove_if(channels_.begin(),
                                   channels_.end(),
                                   [&](const ChannelPtr& c) { return !c->isMath && !present.contains(c->id); }),
                    channels_.end());
    Q_EMIT channelsChanged();
}

ChannelPtr ChannelRegistry::addMathChannel(const QString& name)
{
    auto channel = std::make_shared<Channel>();
    channel->id = QStringLiteral("math:%1").arg(++mathCounter_);
    channel->name = name;
    channel->isMath = true;
    channel->color = nextColor();
    channel->enabled = true;
    channel->buffer->setCapacity(1 << 20);
    channels_.push_back(channel);
    Q_EMIT channelsChanged();
    return channel;
}

void ChannelRegistry::remove(const QString& id)
{
    channels_.erase(std::remove_if(channels_.begin(), channels_.end(), [&](const ChannelPtr& c) { return c->id == id; }), channels_.end());
    Q_EMIT channelsChanged();
}

void ChannelRegistry::setEnabled(const ChannelPtr& channel, bool enabled)
{
    channel->enabled = enabled;
    Q_EMIT channelsChanged();
}

QByteArray ChannelRegistry::saveSettings() const
{
    QJsonArray array;
    for (const auto& c : channels_)
    {
        QJsonObject o;
        o[QStringLiteral("id")] = c->id;
        o[QStringLiteral("name")] = c->name;
        o[QStringLiteral("unit")] = c->unit;
        o[QStringLiteral("enabled")] = c->enabled.load();
        o[QStringLiteral("scaleA")] = c->scaleA.load();
        o[QStringLiteral("scaleB")] = c->scaleB.load();
        o[QStringLiteral("tare")] = c->tare.load();
        o[QStringLiteral("color")] = c->color.name();
        o[QStringLiteral("alarmEnabled")] = c->alarmEnabled.load();
        o[QStringLiteral("alarmLow")] = c->alarmLow.load();
        o[QStringLiteral("alarmHigh")] = c->alarmHigh.load();
        o[QStringLiteral("isMath")] = c->isMath;
        if (c->isMath)
        {
            o[QStringLiteral("expression")] = c->mathExpression;
            o[QStringLiteral("inputs")] = QJsonArray::fromStringList(c->mathInputs);
            o[QStringLiteral("filter")] = c->mathFilterType;
            o[QStringLiteral("cutoff")] = c->mathFilterCutoff;
            o[QStringLiteral("cutoff2")] = c->mathFilterCutoff2;
            o[QStringLiteral("order")] = c->mathFilterOrder;
            o[QStringLiteral("window")] = c->mathWindow;
        }
        array.push_back(o);
    }
    return QJsonDocument(array).toJson(QJsonDocument::Compact);
}

void ChannelRegistry::loadSettings(const QByteArray& json)
{
    const auto doc = QJsonDocument::fromJson(json);
    for (const auto& value : doc.array())
    {
        const auto o = value.toObject();
        const QString id = o[QStringLiteral("id")].toString();
        ChannelPtr c = find(id);
        if (!c && o[QStringLiteral("isMath")].toBool())
        {
            c = std::make_shared<Channel>();
            c->id = id;
            c->isMath = true;
            c->buffer->setCapacity(1 << 20);
            channels_.push_back(c);
            mathCounter_ = std::max(mathCounter_, id.mid(5).toInt());
        }
        if (!c)
            continue;  // device not connected: settings cannot be applied
        c->name = o[QStringLiteral("name")].toString(c->name);
        if (c->isMath)
            c->unit = o[QStringLiteral("unit")].toString();
        c->enabled = o[QStringLiteral("enabled")].toBool(c->enabled);
        c->scaleA = o[QStringLiteral("scaleA")].toDouble(1.0);
        c->scaleB = o[QStringLiteral("scaleB")].toDouble(0.0);
        c->tare = o[QStringLiteral("tare")].toDouble(0.0);
        if (o.contains(QStringLiteral("color")))
            c->color = QColor(o[QStringLiteral("color")].toString());
        c->alarmEnabled = o[QStringLiteral("alarmEnabled")].toBool(false);
        c->alarmLow = o[QStringLiteral("alarmLow")].toDouble(0.0);
        c->alarmHigh = o[QStringLiteral("alarmHigh")].toDouble(0.0);
        if (c->isMath)
        {
            c->mathExpression = o[QStringLiteral("expression")].toString();
            c->mathInputs.clear();
            for (const auto& in : o[QStringLiteral("inputs")].toArray())
                c->mathInputs << in.toString();
            c->mathFilterType = o[QStringLiteral("filter")].toString();
            c->mathFilterCutoff = o[QStringLiteral("cutoff")].toDouble(100.0);
            c->mathFilterCutoff2 = o[QStringLiteral("cutoff2")].toDouble(200.0);
            c->mathFilterOrder = o[QStringLiteral("order")].toInt(2);
            c->mathWindow = o[QStringLiteral("window")].toInt(10);
        }
    }
    Q_EMIT channelsChanged();
}

}  // namespace daq_studio
