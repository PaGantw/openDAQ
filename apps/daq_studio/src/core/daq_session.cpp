#include "core/daq_session.h"

#include <opendaq/version.h>

#include <QRegularExpression>
#include <QStringList>
#include <QTcpSocket>

#include <chrono>
#include <stdexcept>
#include <thread>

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

SignalSnapshot snapshotSignal(const daq::SignalPtr& signal)
{
    SignalSnapshot s;
    s.name = toQString(signal.getName());
    s.globalId = toQString(signal.getGlobalId());

    const auto descriptor = signal.getDescriptor();
    if (descriptor.assigned())
    {
        s.sampleType = sampleTypeName(descriptor.getSampleType());
        const auto unit = descriptor.getUnit();
        if (unit.assigned())
            s.unit = toQString(unit.getSymbol());
    }
    return s;
}

namespace
{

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

// openDAQ only reports "Failed to create device" when no module knows the prefix.
bool isPrefixSupported(const daq::InstancePtr& instance, const QString& prefix)
{
    for (const auto& module : instance.getModuleManager().getModules())
        for (const auto& [id, type] : module.getAvailableDeviceTypes())
            if (toQString(type.getConnectionStringPrefix()) == prefix)
                return true;
    return false;
}

}  // namespace

DaqSession::DaqSession(const QString& modulePath)
    : instance_(daq::Instance(modulePath.toStdString()))
{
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
            waitForSignals(device);
        return device;
    }
    catch (const daq::DaqException& e)
    {
        throw std::runtime_error(e.what());
    }
}

void DaqSession::removeDevice(const QString& globalId)
{
    for (const auto& device : instance_.getDevices())
    {
        if (toQString(device.getGlobalId()) == globalId)
        {
            instance_.removeDevice(device);
            return;
        }
    }
}

void DaqSession::removeAllDevices()
{
    for (const auto& device : instance_.getDevices())
        instance_.removeDevice(device);
}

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

        for (const auto& channel : device.getChannelsRecursive())
        {
            ChannelSnapshot c;
            c.name = toQString(channel.getName());
            c.globalId = toQString(channel.getGlobalId());
            c.active = channel.getActive();

            QStringList domainIds;
            for (const auto& signal : channel.getSignals())
            {
                c.signalList.push_back(snapshotSignal(signal));
                const auto domain = signal.getDomainSignal();
                if (!domain.assigned())
                    continue;
                const auto domainId = toQString(domain.getGlobalId());
                if (domainIds.contains(domainId))
                    continue;
                domainIds.push_back(domainId);
                // Domain (time) signals are not always listed by the channel itself.
                bool listed = false;
                for (const auto& existing : c.signalList)
                    listed = listed || existing.globalId == domainId;
                if (!listed)
                    c.signalList.push_back(snapshotSignal(domain));
            }
            for (auto& s : c.signalList)
                s.isDomainSignal = domainIds.contains(s.globalId);

            d.channels.push_back(c);
        }

        QStringList deviceDomainIds;
        for (const auto& signal : device.getSignals())
        {
            d.signalList.push_back(snapshotSignal(signal));
            const auto domain = signal.getDomainSignal();
            if (domain.assigned())
                deviceDomainIds.push_back(toQString(domain.getGlobalId()));
        }
        for (auto& s : d.signalList)
            s.isDomainSignal = deviceDomainIds.contains(s.globalId);

        result.push_back(d);
    }
    return result;
}

}  // namespace daq_studio
