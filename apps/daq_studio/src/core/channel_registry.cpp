#include "core/channel_registry.h"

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
    static const char* palette[] = {"#2f81f7", "#f0883e", "#2da44e", "#db61a2", "#8957e5", "#1b9aaa", "#d1242f", "#bf8700",
                                    "#6e7781", "#0a7ea4", "#a475f9", "#57ab5a"};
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
                    // Signal path inside the device, without the device id that can differ between sessions
                    channel->storageKey = device.connectionString + QLatin1Char('|') + signal.globalId.mid(device.globalId.size());
                    channel->unit = signal.unit;
                    if (enabledCount < maxAutoEnabled)
                    {
                        channel->enabled = true;
                        ++enabledCount;
                    }
                    const auto stored = stored_.constFind(channel->storageKey);
                    if (stored != stored_.constEnd())
                        applyJson(*channel, *stored);
                    channels_.push_back(channel);
                }
                channel->deviceName = device.name;
                channel->groupName = group.name;
                if (channel->unit == channel->deviceUnit || channel->unit.isEmpty())
                    channel->unit = signal.unit;  // not changed by the user
                channel->deviceUnit = signal.unit;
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

    // Drop device channels whose signal disappeared (device removed), but remember what the user set
    for (const auto& c : channels_)
        if (!c->isMath && !present.contains(c->id))
            stored_[c->storageKey] = toJson(*c);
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

void ChannelRegistry::rename(const ChannelPtr& channel, const QString& name)
{
    channel->name = name;
    Q_EMIT settingsChanged();
}

void ChannelRegistry::setUnit(const ChannelPtr& channel, const QString& unit)
{
    channel->unit = unit;
    Q_EMIT settingsChanged();
}

void ChannelRegistry::setColor(const ChannelPtr& channel, const QColor& color)
{
    channel->color = color;
    Q_EMIT settingsChanged();
}

QJsonObject ChannelRegistry::toJson(const Channel& c)
{
    QJsonObject o;
    o[QStringLiteral("name")] = c.name;
    if (c.unit != c.deviceUnit)
        o[QStringLiteral("unit")] = c.unit;  // otherwise follow the unit reported by the device
    o[QStringLiteral("enabled")] = c.enabled.load();
    o[QStringLiteral("scaleA")] = c.scaleA.load();
    o[QStringLiteral("scaleB")] = c.scaleB.load();
    o[QStringLiteral("color")] = c.color.name();
    o[QStringLiteral("alarmEnabled")] = c.alarmEnabled.load();
    o[QStringLiteral("alarmLow")] = c.alarmLow.load();
    o[QStringLiteral("alarmHigh")] = c.alarmHigh.load();
    return o;
}

void ChannelRegistry::applyJson(Channel& c, const QJsonObject& o)
{
    c.name = o[QStringLiteral("name")].toString(c.name);
    c.unit = o[QStringLiteral("unit")].toString(c.unit);
    c.enabled = o[QStringLiteral("enabled")].toBool(c.enabled);
    c.scaleA = o[QStringLiteral("scaleA")].toDouble(1.0);
    c.scaleB = o[QStringLiteral("scaleB")].toDouble(0.0);
    const QColor color(o[QStringLiteral("color")].toString());
    if (color.isValid())
        c.color = color;
    c.alarmEnabled = o[QStringLiteral("alarmEnabled")].toBool(false);
    c.alarmLow = o[QStringLiteral("alarmLow")].toDouble(0.0);
    c.alarmHigh = o[QStringLiteral("alarmHigh")].toDouble(0.0);
}

QByteArray ChannelRegistry::saveSettings() const
{
    auto all = stored_;
    for (const auto& c : channels_)
        if (!c->isMath && !c->storageKey.isEmpty())
            all[c->storageKey] = toJson(*c);
    QJsonObject root;
    for (auto it = all.constBegin(); it != all.constEnd(); ++it)
        root[it.key()] = it.value();
    return QJsonDocument(root).toJson(QJsonDocument::Compact);
}

void ChannelRegistry::loadSettings(const QByteArray& json)
{
    const auto root = QJsonDocument::fromJson(json).object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it)
        stored_[it.key()] = it.value().toObject();
    for (const auto& c : channels_)
    {
        const auto stored = stored_.constFind(c->storageKey);
        if (stored != stored_.constEnd())
            applyJson(*c, *stored);
    }
    Q_EMIT channelsChanged();
}

}  // namespace daq_studio

namespace daq_studio
{

QJsonArray ChannelRegistry::mathChannelsToJson() const
{
    QJsonArray array;
    for (const auto& c : channels_)
    {
        if (!c->isMath)
            continue;
        QJsonObject o;
        o[QStringLiteral("name")] = c->name;
        o[QStringLiteral("unit")] = c->unit;
        o[QStringLiteral("expression")] = c->mathExpression;
        o[QStringLiteral("inputs")] = QJsonArray::fromStringList(c->mathInputs);
        o[QStringLiteral("filter")] = c->mathFilterType;
        o[QStringLiteral("cutoff")] = c->mathFilterCutoff;
        o[QStringLiteral("cutoff2")] = c->mathFilterCutoff2;
        o[QStringLiteral("order")] = c->mathFilterOrder;
        o[QStringLiteral("window")] = c->mathWindow;
        o[QStringLiteral("alarmEnabled")] = c->alarmEnabled.load();
        o[QStringLiteral("alarmLow")] = c->alarmLow.load();
        o[QStringLiteral("alarmHigh")] = c->alarmHigh.load();
        array.push_back(o);
    }
    return array;
}

void ChannelRegistry::removeMathChannels()
{
    channels_.erase(std::remove_if(channels_.begin(), channels_.end(), [](const ChannelPtr& c) { return c->isMath; }), channels_.end());
    Q_EMIT channelsChanged();
}

void ChannelRegistry::mathChannelsFromJson(const QJsonArray& array)
{
    for (const auto& value : array)
    {
        const auto o = value.toObject();
        const auto c = addMathChannel(o[QStringLiteral("name")].toString(QStringLiteral("Math")));
        c->unit = o[QStringLiteral("unit")].toString();
        c->mathExpression = o[QStringLiteral("expression")].toString(QStringLiteral("a"));
        c->mathInputs.clear();
        for (const auto& id : o[QStringLiteral("inputs")].toArray())
            c->mathInputs << id.toString();
        c->mathFilterType = o[QStringLiteral("filter")].toString();
        c->mathFilterCutoff = o[QStringLiteral("cutoff")].toDouble(100.0);
        c->mathFilterCutoff2 = o[QStringLiteral("cutoff2")].toDouble(200.0);
        c->mathFilterOrder = o[QStringLiteral("order")].toInt(2);
        c->mathWindow = o[QStringLiteral("window")].toInt(10);
        c->alarmEnabled = o[QStringLiteral("alarmEnabled")].toBool(false);
        c->alarmLow = o[QStringLiteral("alarmLow")].toDouble(0.0);
        c->alarmHigh = o[QStringLiteral("alarmHigh")].toDouble(0.0);
        if (const auto first = find(c->mathInputs.value(0)))
            c->sampleRate = first->sampleRate;
    }
    Q_EMIT channelsChanged();
}

}  // namespace daq_studio
