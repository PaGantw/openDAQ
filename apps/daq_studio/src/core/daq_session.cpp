#include "core/daq_session.h"
#include <QObject>

#include <opendaq/version.h>
#include <opendaq/instance_factory.h>
#include <opendaq/logger_sink_factory.h>
#include <opendaq/module_manager_ptr.h>

#include <QSet>
#include <QRegularExpression>
#include <QStringList>
#include <QTcpSocket>
#include <QUrl>

#include <chrono>
#include <thread>

#include <stdexcept>

namespace daq_studio
{

QString toQString(const daq::StringPtr& str)
{
    if (!str.assigned())
        return {};
    return QString::fromStdString(str.toStdString());
}

QString sampleTypeName(daq::SampleType type)
{
    switch (type)
    {
        case daq::SampleType::Float32: return QStringLiteral("Float32");
        case daq::SampleType::Float64: return QStringLiteral("Float64");
        case daq::SampleType::Int8: return QStringLiteral("Int8");
        case daq::SampleType::UInt8: return QStringLiteral("UInt8");
        case daq::SampleType::Int16: return QStringLiteral("Int16");
        case daq::SampleType::UInt16: return QStringLiteral("UInt16");
        case daq::SampleType::Int32: return QStringLiteral("Int32");
        case daq::SampleType::UInt32: return QStringLiteral("UInt32");
        case daq::SampleType::Int64: return QStringLiteral("Int64");
        case daq::SampleType::UInt64: return QStringLiteral("UInt64");
        case daq::SampleType::RangeInt64: return QStringLiteral("RangeInt64");
        case daq::SampleType::ComplexFloat32: return QStringLiteral("ComplexFloat32");
        case daq::SampleType::ComplexFloat64: return QStringLiteral("ComplexFloat64");
        case daq::SampleType::Binary: return QStringLiteral("Binary");
        case daq::SampleType::String: return QStringLiteral("String");
        case daq::SampleType::Struct: return QStringLiteral("Struct");
        default: return QStringLiteral("Other");
    }
}

bool isNumericSampleType(daq::SampleType type)
{
    switch (type)
    {
        case daq::SampleType::Float32:
        case daq::SampleType::Float64:
        case daq::SampleType::Int8:
        case daq::SampleType::UInt8:
        case daq::SampleType::Int16:
        case daq::SampleType::UInt16:
        case daq::SampleType::Int32:
        case daq::SampleType::UInt32:
        case daq::SampleType::Int64:
        case daq::SampleType::UInt64:
            return true;
        default:
            return false;
    }
}

int DeviceSnapshot::signalCount() const
{
    int n = 0;
    for (const auto& g : groups)
        for (const auto& s : g.signalList)
            if (!s.isDomainSignal)
                ++n;
    return n;
}

namespace
{

// Sample rate in Hz from the domain signal's linear rule and tick resolution; 0 if it cannot be determined.
double domainSampleRate(const daq::SignalPtr& signal)
{
    try
    {
        const auto domain = signal.getDomainSignal();
        if (!domain.assigned())
            return 0.0;
        const auto descriptor = domain.getDescriptor();
        if (!descriptor.assigned())
            return 0.0;
        const auto rule = descriptor.getRule();
        const auto res = descriptor.getTickResolution();
        if (!rule.assigned() || !res.assigned() || rule.getType() != daq::DataRuleType::Linear)
            return 0.0;
        const auto params = rule.getParameters();
        if (!params.assigned() || !params.hasKey("delta"))
            return 0.0;
        const double delta = static_cast<double>(params.get("delta"));
        const double resolution = static_cast<double>(res.getNumerator()) / static_cast<double>(res.getDenominator());
        const double period = delta * resolution;
        return period > 0.0 ? 1.0 / period : 0.0;
    }
    catch (...)
    {
        return 0.0;
    }
}

SignalSnapshot snapshotSignalImpl(const daq::SignalPtr& signal)
{
    SignalSnapshot s;
    s.signal = signal;
    s.name = toQString(signal.getName());
    s.globalId = toQString(signal.getGlobalId());

    const auto descriptor = signal.getDescriptor();
    if (descriptor.assigned())
    {
        const auto type = descriptor.getSampleType();
        s.sampleType = sampleTypeName(type);
        s.isNumeric = isNumericSampleType(type);
        const auto unit = descriptor.getUnit();
        if (unit.assigned())
            s.unit = toQString(unit.getSymbol());
    }
    s.sampleRate = domainSampleRate(signal);
    return s;
}

QString kindOf(const daq::ComponentPtr& component)
{
    if (component.supportsInterface<daq::IChannel>())
        return QStringLiteral("channel");
    if (component.supportsInterface<daq::IFunctionBlock>())
        return QStringLiteral("functionblock");
    return QStringLiteral("device");
}

QString propertyTypeName(daq::CoreType type)
{
    switch (type)
    {
        case daq::ctBool: return QStringLiteral("bool");
        case daq::ctInt: return QStringLiteral("int");
        case daq::ctFloat: return QStringLiteral("float");
        case daq::ctString: return QStringLiteral("string");
        default: return QStringLiteral("other");
    }
}

QVariant toVariant(const daq::BaseObjectPtr& value, const QString& type)
{
    if (!value.assigned())
        return {};
    try
    {
        if (type == QLatin1String("bool"))
            return static_cast<bool>(value);
        if (type == QLatin1String("int"))
            return static_cast<qlonglong>(static_cast<int64_t>(value));
        if (type == QLatin1String("float"))
            return static_cast<double>(value);
        if (type == QLatin1String("string"))
            return toQString(daq::StringPtr(value));
        return toQString(daq::StringPtr::Borrow(value.toString()));
    }
    catch (...)
    {
        return {};
    }
}

constexpr quint16 LtDefaultPort = 7414;
constexpr quint16 HttpPort = 80;
constexpr int PortProbeTimeoutMs = 1500;

bool isLtStreaming(const QString& connectionString)
{
    return connectionString.startsWith(QLatin1String("daq.lt://")) || connectionString.startsWith(QLatin1String("daq.ws://"));
}

bool isPortOpen(const QString& host, quint16 port)
{
    QTcpSocket socket;
    socket.connectToHost(host, port);
    const bool open = socket.waitForConnected(PortProbeTimeoutMs);
    socket.abort();
    return open;
}

// LT streaming devices announce their signals after the connection is established.
// Returns when the signal count has stopped changing, or after the timeout.
void waitForSignals(const daq::DevicePtr& device)
{
    using namespace std::chrono;
    constexpr auto Timeout = seconds(6);
    constexpr auto SettleTime = seconds(1);

    const auto start = steady_clock::now();
    auto lastChange = start;
    daq::SizeT count = 0;
    while (steady_clock::now() - start < Timeout)
    {
        const auto current = device.getSignals().getCount();
        if (current != count)
        {
            count = current;
            lastChange = steady_clock::now();
        }
        if (count > 0 && steady_clock::now() - lastChange >= SettleTime)
            return;
        std::this_thread::sleep_for(milliseconds(50));
    }
}

// Drops every packet; used by ports that only exist to keep a signal subscribed.
class DiscardPackets : public daq::ImplementationOfWeak<daq::IInputPortNotifications>
{
public:
    daq::ErrCode INTERFACE_FUNC acceptsSignal(daq::IInputPort*, daq::ISignal*, daq::Bool* accept) override
    {
        *accept = daq::True;
        return OPENDAQ_SUCCESS;
    }
    daq::ErrCode INTERFACE_FUNC connected(daq::IInputPort*) override { return OPENDAQ_SUCCESS; }
    daq::ErrCode INTERFACE_FUNC disconnected(daq::IInputPort*) override { return OPENDAQ_SUCCESS; }
    daq::ErrCode INTERFACE_FUNC packetReceived(daq::IInputPort* port) override
    {
        return daq::daqTry([&]
        {
            const auto connection = daq::InputPortPtr::Borrow(port).getConnection();
            if (connection.assigned())
                connection.dequeueAll();
        });
    }
};

// openDAQ only reports "Failed to create device" when no module knows the prefix.
bool isPrefixSupported(const daq::InstancePtr& instance, const QString& prefix)
{
    for (const auto& module : instance.getModuleManager().getModules())
        for (const auto& [id, type] : module.getAvailableDeviceTypes())
            if (toQString(type.getConnectionStringPrefix()) == prefix)
                return true;
    return false;
}


daq::InstancePtr createInstance(const QString& modulePath, const QString& logFile)
{
    auto builder = daq::InstanceBuilder();
    builder.setGlobalLogLevel(daq::LogLevel::Debug);
    if (!modulePath.isEmpty())
        builder.setModulePath(modulePath.toStdString());
    if (!logFile.isEmpty())
        builder.addLoggerSink(daq::BasicFileLoggerSink(logFile.toStdString()));
    return builder.build();
}
}  // namespace

SignalSnapshot snapshotSignal(const daq::SignalPtr& signal)
{
    return snapshotSignalImpl(signal);
}

DaqSession::DaqSession(const QString& modulePath, const QString& logFile)
    : instance_(createInstance(modulePath, logFile))
{
}

QStringList DaqSession::moduleDiagnostics() const
{
    QStringList lines;
    try
    {
        auto manager = instance_.getModuleManager();
        for (const auto& module : manager.getModules())
        {
            QString line = QObject::tr("模組：") + toQString(module.getModuleInfo().getName());
            QStringList types;
            try
            {
                for (const auto& [id, type] : module.getAvailableDeviceTypes())
                    types << toQString(type.getConnectionStringPrefix()) + QStringLiteral("://");
            }
            catch (...) {}
            try
            {
                for (const auto& [id, type] : module.getAvailableStreamingTypes())
                    types << toQString(type.getConnectionStringPrefix()) + QObject::tr("://(串流)");
            }
            catch (...) {}
            if (!types.isEmpty())
                line += QObject::tr("，連線前綴：") + types.join(QStringLiteral(" "));
            lines << line;
        }
        if (lines.isEmpty())
            lines << QObject::tr("沒有載入任何模組！請確認模組路徑下有 *.module.dll");
    }
    catch (const std::exception& e)
    {
        lines << QObject::tr("無法列出模組：") + QString::fromLocal8Bit(e.what());
    }
    return lines;
}

DaqSession::DaqSession(const daq::InstancePtr& instance)
    : instance_(instance)
{
}

DaqSession::~DaqSession()
{
    try
    {
        removeAllDevices();
    }
    catch (...)
    {
    }
}

QString DaqSession::sdkVersion()
{
    unsigned int major = 0, minor = 0, patch = 0;
    daqOpenDaqGetVersion(&major, &minor, &patch);
    return QStringLiteral("%1.%2.%3").arg(major).arg(minor).arg(patch);
}

// [learn:discover]
QVector<AvailableDeviceInfo> DaqSession::availableDevices()
{
    QVector<AvailableDeviceInfo> result;
    for (const auto& info : instance_.getAvailableDevices())
    {
        AvailableDeviceInfo d;
        d.name = toQString(info.getName());
        d.connectionString = toQString(info.getConnectionString());
        d.manufacturer = toQString(info.getManufacturer());
        d.model = toQString(info.getModel());
        d.serialNumber = toQString(info.getSerialNumber());
        result.push_back(d);
    }
    return result;
}
// [/learn:discover]

QString DaqSession::resolveConnectionString(const QString& connectionString)
{
    // prefix, host (name, IPv4 or [IPv6]), optional path - and no port
    static const QRegularExpression withoutPort(QStringLiteral(R"(^(daq\.(?:lt|ws)://)(\[[^\]]+\]|[^:/\[\]\s]+)(/.*)?$)"));
    const auto match = withoutPort.match(connectionString);
    if (!match.hasMatch())
        return connectionString;

    QString host = match.captured(2);
    if (host.startsWith(QLatin1Char('[')))
        host = host.mid(1, host.size() - 2);
    if (isPortOpen(host, LtDefaultPort) || !isPortOpen(host, HttpPort))
        return connectionString;

    QString path = match.captured(3);
    if (path.isEmpty() || path == QLatin1String("/"))
        path = QStringLiteral("/stream");
    return match.captured(1) + match.captured(2) + QStringLiteral(":%1").arg(HttpPort) + path;
}

bool DaqSession::isLtConnection(const QString& connectionString)
{
    return isLtStreaming(connectionString);
}

bool DaqSession::isReachable(const QString& connectionString)
{
    if (!isLtStreaming(connectionString))
        return true;
    const QUrl url(connectionString);
    if (!url.isValid() || url.host().isEmpty())
        return true;
    if (url.port() > 0)
        return isPortOpen(url.host(), static_cast<quint16>(url.port()));
    return isPortOpen(url.host(), LtDefaultPort) || isPortOpen(url.host(), HttpPort);
}

// [learn:add-device]
daq::DevicePtr DaqSession::addDevice(const QString& connectionString)
{
    const auto prefixEnd = connectionString.indexOf(QLatin1String("://"));
    const QString prefix = connectionString.left(prefixEnd);
    if (prefixEnd > 0 && prefix != QLatin1String("daq") && !isPrefixSupported(instance_, prefix))
    {
        throw std::runtime_error("No loaded openDAQ module supports \"" + prefix.toStdString() +
                                 "://\". Check that the matching *.module.dll / *.module.so is in the module folder.");
    }

    try
    {
        const auto device = instance_.addDevice(resolveConnectionString(connectionString).toStdString());
        if (isLtStreaming(connectionString))
        {
            waitForSignals(device);
            if (device.getSignals().getCount() == 0)
            {
                // The HBK BMX60 accepts a second connection but closes it without announcing signals.
                instance_.removeDevice(device);
                throw std::runtime_error("The device was reached but did not announce any signals. "
                                         "It may already be streaming to another program or openDAQ Studio window; close that one and try again.");
            }
            keepSubscribed(device);
        }
        return device;
    }
    catch (const daq::DaqException& e)
    {
        throw std::runtime_error(e.what());
    }
}
// [/learn:add-device]

// The LT client library keeps counting samples across subscriptions, while devices such as the HBK BMX60
// restart at index 0 with every subscription. Time stamps are therefore wrong, by a different amount for
// each channel, after a signal was unsubscribed and subscribed again. Staying subscribed avoids that when
// the acquisition is stopped and started.
void DaqSession::keepSubscribed(const daq::DevicePtr& device)
{
    const auto deviceId = toQString(device.getGlobalId());
    for (const auto& signal : device.getSignals())
    {
        if (!signal.getDomainSignal().assigned())
            continue;
        Subscription s;
        s.deviceId = deviceId;
        s.listener = daq::createWithImplementation<daq::IInputPortNotifications, DiscardPackets>();
        s.port = daq::InputPort(instance_.getContext(), nullptr, "keep_subscribed");
        s.port.setListener(s.listener);
        s.port.setNotificationMethod(daq::PacketReadyNotification::SameThread);
        s.port.connect(signal);
        subscriptions_.push_back(std::move(s));
    }
}

void DaqSession::releaseSubscriptions(const QString& deviceId)
{
    for (auto it = subscriptions_.begin(); it != subscriptions_.end();)
    {
        if (it->deviceId != deviceId)
        {
            ++it;
            continue;
        }
        it->port.disconnect();
        it = subscriptions_.erase(it);
    }
}

void DaqSession::removeDevice(const QString& globalId)
{
    for (const auto& device : instance_.getDevices())
    {
        if (toQString(device.getGlobalId()) == globalId)
        {
            releaseSubscriptions(globalId);
            instance_.removeDevice(device);
            return;
        }
    }
}

void DaqSession::removeAllDevices()
{
    for (const auto& device : instance_.getDevices())
    {
        releaseSubscriptions(toQString(device.getGlobalId()));
        instance_.removeDevice(device);
    }
}

// [learn:list-signals]
QVector<DeviceSnapshot> DaqSession::devices() const
{
    QVector<DeviceSnapshot> result;
    for (const auto& device : instance_.getDevices())
    {
        DeviceSnapshot d;
        d.name = toQString(device.getName());
        d.globalId = toQString(device.getGlobalId());

        const auto info = device.getInfo();
        if (info.assigned())
        {
            d.connectionString = toQString(info.getConnectionString());
            d.manufacturer = toQString(info.getManufacturer());
            d.model = toQString(info.getModel());
            d.serialNumber = toQString(info.getSerialNumber());
        }

        // Collect every signal of the device (also those of sub-devices and function blocks) and group them by
        // the component that owns them, so devices that expose signals outside of "channels" are handled too.
        const auto signals_ = device.getSignalsRecursive();
        QSet<QString> domainIds;
        for (const auto& signal : signals_)
        {
            const auto domain = signal.getDomainSignal();
            if (domain.assigned())
                domainIds.insert(toQString(domain.getGlobalId()));
        }

        QVector<GroupSnapshot> groups;
        for (const auto& signal : signals_)
        {
            auto snapshot = snapshotSignalImpl(signal);
            if (domainIds.contains(snapshot.globalId))
                continue;  // time axes are shown through their value signal

            // Walk up from the signal folder to the channel / function block / device that owns it.
            daq::ComponentPtr parent = signal.getParent();
            while (parent.assigned() && !parent.supportsInterface<daq::IChannel>() &&
                   !parent.supportsInterface<daq::IFunctionBlock>() && !parent.supportsInterface<daq::IDevice>())
                parent = parent.getParent();
            const QString parentId = parent.assigned() ? toQString(parent.getGlobalId()) : d.globalId;

            int index = -1;
            for (int i = 0; i < groups.size(); ++i)
                if (groups[i].globalId == parentId)
                    index = i;
            if (index < 0)
            {
                GroupSnapshot g;
                g.globalId = parentId;
                g.name = parent.assigned() ? toQString(parent.getName()) : d.name;
                if (parentId == d.globalId)
                    g.name = d.name;
                g.kind = parent.assigned() ? kindOf(parent) : QStringLiteral("device");
                g.active = parent.assigned() ? static_cast<bool>(parent.getActive()) : true;
                groups.push_back(g);
                index = groups.size() - 1;
            }
            groups[index].signalList.push_back(snapshot);
        }
        d.groups = groups;
        result.push_back(d);
    }
    return result;
}
// [/learn:list-signals]

QVector<PropertyInfo> DaqSession::properties(const QString& globalId) const
{
    QVector<PropertyInfo> result;
    daq::ComponentPtr component;
    try
    {
        component = instance_.findComponent(globalId.toStdString());
    }
    catch (...)
    {
        return result;
    }
    if (!component.assigned())
        return result;

    for (const auto& property : component.getVisibleProperties())
    {
        try
        {
            PropertyInfo p;
            p.name = toQString(property.getName());
            p.type = propertyTypeName(property.getValueType());
            p.readOnly = property.getReadOnly();
            if (property.getDescription().assigned())
                p.description = toQString(property.getDescription());
            if (property.getUnit().assigned())
                p.unit = toQString(property.getUnit().getSymbol());
            if (property.getMinValue().assigned())
                p.minValue = static_cast<double>(property.getMinValue());
            if (property.getMaxValue().assigned())
                p.maxValue = static_cast<double>(property.getMaxValue());

            const auto selection = property.getSelectionValues();
            if (selection.assigned() && p.type != QLatin1String("other"))
            {
                // Selection properties: the value is the index in the list, or the key in the dictionary.
                p.type = QStringLiteral("enum");
                if (selection.supportsInterface<daq::IList>())
                {
                    for (const auto& item : daq::ListPtr<daq::IBaseObject>(selection))
                    {
                        p.choiceValues << QVariant::fromValue<qlonglong>(p.choices.size());
                        p.choices << toQString(daq::StringPtr::Borrow(item.toString()));
                    }
                }
                else if (selection.supportsInterface<daq::IDict>())
                {
                    for (const auto& item : daq::DictPtr<daq::IInteger, daq::IBaseObject>(selection))
                    {
                        p.choiceValues << QVariant::fromValue<qlonglong>(static_cast<daq::Int>(item.first));
                        p.choices << toQString(daq::StringPtr::Borrow(item.second.toString()));
                    }
                }
                p.value = toVariant(component.getPropertyValue(property.getName()), QStringLiteral("int"));
            }
            else
            {
                p.value = toVariant(component.getPropertyValue(property.getName()), p.type);
            }
            result.push_back(p);
        }
        catch (...)
        {
            // skip properties that cannot be read
        }
    }
    return result;
}

// [learn:set-property]
QString DaqSession::setProperty(const QString& globalId, const QString& name, const QVariant& value)
{
    try
    {
        const auto component = instance_.findComponent(globalId.toStdString());
        if (!component.assigned())
            return QObject::tr("找不到元件：%1").arg(globalId);
        const auto property = component.getProperty(name.toStdString());
        daq::BaseObjectPtr object;
        if (property.getSelectionValues().assigned())
            object = daq::Integer(value.toLongLong());
        else
        {
            switch (property.getValueType())
            {
                case daq::ctBool: object = daq::Boolean(value.toBool()); break;
                case daq::ctInt: object = daq::Integer(value.toLongLong()); break;
                case daq::ctFloat: object = daq::Floating(value.toDouble()); break;
                case daq::ctString: object = daq::String(value.toString().toStdString()); break;
                default: return QObject::tr("不支援此屬性型別");
            }
        }
        component.setPropertyValue(name.toStdString(), object);
        return {};
    }
    catch (const std::exception& e)
    {
        return QString::fromLocal8Bit(e.what());
    }
}
// [/learn:set-property]

}  // namespace daq_studio
