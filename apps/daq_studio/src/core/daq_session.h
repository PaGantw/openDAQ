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

// DaqSession: thin wrapper around an openDAQ Instance.
// Contains no widget code, so it can be reused by the GUI, the --self-test
// command line mode and (later) unit tests.

#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <vector>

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
    double sampleRate = 0.0;  // Hz, 0 = unknown
    bool isDomainSignal = false;
    bool isNumeric = false;
    daq::SignalPtr signal;
};

// A component that owns signals: a channel, a function block or the device itself.
struct GroupSnapshot
{
    QString name;
    QString globalId;
    QString kind;  // "channel", "functionblock" or "device"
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
    QVector<GroupSnapshot> groups;

    int signalCount() const;
};

struct PropertyInfo
{
    QString name;
    QString description;
    QString unit;
    QString type;  // "bool", "int", "float", "string", "enum", "other"
    QVariant value;
    QVariant minValue, maxValue;
    QStringList choices;        // for "enum"
    QVariantList choiceValues;  // property value of each choice
    bool readOnly = false;
};

class DaqSession
{
public:
    // modulePath: folder containing the *.module.dll / *.module.so files.
    // An empty path lets openDAQ use its default search location.
    explicit DaqSession(const QString& modulePath = {}, const QString& logFile = {});
    // Loaded modules and the connection prefixes they accept (for the message log).
    QStringList moduleDiagnostics() const;
    explicit DaqSession(const daq::InstancePtr& instance);
    ~DaqSession();

    DaqSession(const DaqSession&) = delete;
    DaqSession& operator=(const DaqSession&) = delete;

    static QString sdkVersion();

    // Scans for devices (simulated ones plus mDNS discovery on the LAN).
    // Blocks for a few seconds while discovery runs.
    QVector<AvailableDeviceInfo> availableDevices();

    // Connects to a device, e.g. "daqref://device0" (simulated) or
    // "daq.lt://192.168.1.10/stream" (WebSocket streaming).
    // Throws std::runtime_error with a readable message on failure.
    // LT streaming strings (daq.lt://) may omit the port; waits until signals are announced.
    daq::DevicePtr addDevice(const QString& connectionString);
    // daq.lt:// without port: openDAQ would use 7414, but e.g. HBK BMX60 streams on port 80.
    static QString resolveConnectionString(const QString& connectionString);
    // True for LT streaming connection strings (daq.lt://, daq.ws://): the devices that can drop off the network.
    static bool isLtConnection(const QString& connectionString);
    // Quick check (at most a few seconds) whether the host of an LT streaming connection accepts TCP connections.
    // Other connection strings return true. Used before reconnecting after the connection was lost.
    static bool isReachable(const QString& connectionString);
    void removeDevice(const QString& globalId);
    void removeAllDevices();

    QVector<DeviceSnapshot> devices() const;

    // Configurable properties of any component (device, channel, function block, signal) by global id.
    QVector<PropertyInfo> properties(const QString& globalId) const;
    // Returns an empty string on success, otherwise a readable error.
    QString setProperty(const QString& globalId, const QString& name, const QVariant& value);

    daq::InstancePtr instance() const { return instance_; }

private:
    // Keeps the signals of an LT streaming device subscribed while the device is connected.
    void keepSubscribed(const daq::DevicePtr& device);
    void releaseSubscriptions(const QString& deviceId);

    daq::InstancePtr instance_;

    struct Subscription
    {
        QString deviceId;
        daq::InputPortConfigPtr port;
        daq::InputPortNotificationsPtr listener;  // ports hold their listener weakly
    };
    std::vector<Subscription> subscriptions_;
};

QString toQString(const daq::StringPtr& str);
QString sampleTypeName(daq::SampleType type);
SignalSnapshot snapshotSignal(const daq::SignalPtr& signal);
bool isNumericSampleType(daq::SampleType type);

}  // namespace daq_studio
