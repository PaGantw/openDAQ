#include "core/daq_session.h"

#include <opendaq/version.h>

#include <QStringList>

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

namespace
{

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

}  // namespace

DaqSession::DaqSession(const QString& modulePath)
    : instance_(daq::Instance(modulePath.toStdString()))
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

void DaqSession::addDevice(const QString& connectionString)
{
    try
    {
        instance_.addDevice(connectionString.toStdString());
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
        result.push_back(d);
    }
    return result;
}

}  // namespace daq_studio
