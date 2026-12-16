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
    // Signals that belong to the device itself, not to a channel. Streaming-only devices
    // (daq.lt://, e.g. HBK BMX60) have no channels and list all their signals here.
    QVector<SignalSnapshot> signalList;
};

class DaqSession
{
public:
    // modulePath: folder containing the *.module.dll / *.module.so files.
    // An empty path lets openDAQ use its default search location.
    explicit DaqSession(const QString& modulePath = {});
    explicit DaqSession(const daq::InstancePtr& instance);
    ~DaqSession();

    DaqSession(const DaqSession&) = delete;
    DaqSession& operator=(const DaqSession&) = delete;

    static QString sdkVersion();

    // Scans for devices (simulated ones plus mDNS discovery on the LAN).
    // Blocks for a few seconds while discovery runs.
    QVector<AvailableDeviceInfo> availableDevices();

    // Connects to a device, e.g. "daqref://device0" (simulated) or
    // "daq.nd://192.168.1.10" (openDAQ native protocol).
    // LT streaming strings (daq.lt://) may omit the port: see resolveConnectionString().
    // For those devices this also waits a few seconds until their signals are announced.
    // Throws std::runtime_error with a readable message on failure.
    daq::DevicePtr addDevice(const QString& connectionString);

    // openDAQ connects to port 7414 when a daq.lt:// string has no port, but devices such as
    // HBK BMX60 stream from their web server on port 80. If the port is missing and only
    // port 80 answers, returns the string with ":80" (and "/stream" if it has no path).
    static QString resolveConnectionString(const QString& connectionString);

    void removeDevice(const QString& globalId);
    void removeAllDevices();

    QVector<DeviceSnapshot> devices() const;

    daq::InstancePtr instance() const { return instance_; }

private:
    daq::InstancePtr instance_;
};

QString toQString(const daq::StringPtr& str);
QString sampleTypeName(daq::SampleType type);
SignalSnapshot snapshotSignal(const daq::SignalPtr& signal);

}  // namespace daq_studio
