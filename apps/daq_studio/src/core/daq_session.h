#pragma once

// DaqSession: thin wrapper around an openDAQ Instance.
// Contains no widget code, so it can be reused by the GUI, the --self-test
// command line mode and (later) unit tests.

#include <QString>
#include <QVector>

#include <opendaq/opendaq.h>

namespace daq_studio
{

struct AvailableDeviceInfo
{
    QString name;
    QString connectionString;
    QString manufacturer;
    QString model;
    QString serialNumber;
};

struct SignalSnapshot
{
    QString name;
    QString globalId;
    QString unit;
    QString sampleType;
    bool isDomainSignal = false;
};

struct ChannelSnapshot
{
    QString name;
    QString globalId;
    bool active = true;
    QVector<SignalSnapshot> signalList;
};

struct DeviceSnapshot
{
    QString name;
    QString globalId;
    QString connectionString;
    QString manufacturer;
    QString model;
    QString serialNumber;
    QVector<ChannelSnapshot> channels;
};

class DaqSession
{
public:
    // modulePath: folder containing the *.module.dll / *.module.so files.
    // An empty path lets openDAQ use its default search location.
    explicit DaqSession(const QString& modulePath = {});
    ~DaqSession();

    DaqSession(const DaqSession&) = delete;
    DaqSession& operator=(const DaqSession&) = delete;

    static QString sdkVersion();

    // Scans for devices (simulated ones plus mDNS discovery on the LAN).
    // Blocks for a few seconds while discovery runs.
    QVector<AvailableDeviceInfo> availableDevices();

    // Connects to a device, e.g. "daqref://device0" (simulated) or
    // "daq.nd://192.168.1.10" (openDAQ native protocol).
    // Throws std::runtime_error with a readable message on failure.
    void addDevice(const QString& connectionString);
    void removeDevice(const QString& globalId);
    void removeAllDevices();

    QVector<DeviceSnapshot> devices() const;

    daq::InstancePtr instance() const { return instance_; }

private:
    daq::InstancePtr instance_;
};

QString toQString(const daq::StringPtr& str);
QString sampleTypeName(daq::SampleType type);

}  // namespace daq_studio
