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

#include "core/diagnostics.h"

#include <opendaq/opendaq.h>

#include <QStringList>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <thread>
#include <vector>

#include "core/daq_session.h"

namespace daq_studio
{

namespace
{

constexpr auto ReadDuration = std::chrono::seconds(4);

struct SignalProbe
{
    QString name;
    QString error;
    daq::StreamReaderPtr reader;
    std::size_t samples = 0;
    std::size_t gaps = 0;           // steps between samples that differ from the normal step
    std::int64_t step = 0;          // ticks between the first two samples
    std::int64_t largestJump = 0;   // ticks
    std::int64_t firstTick = 0;
    std::int64_t lastTick = 0;
    double min = 0.0;
    double max = 0.0;
    double first = 0.0;
    double last = 0.0;
};

void printModules(QTextStream& out, const daq::InstancePtr& instance)
{
    out << "Loaded modules:\n";
    for (const auto& module : instance.getModuleManager().getModules())
    {
        QStringList prefixes;
        for (const auto& [id, type] : module.getAvailableDeviceTypes())
            prefixes.push_back(QStringLiteral("device ") + toQString(type.getConnectionStringPrefix()) + QStringLiteral("://"));
        for (const auto& [id, type] : module.getAvailableStreamingTypes())
            prefixes.push_back(QStringLiteral("streaming ") + toQString(type.getConnectionStringPrefix()) + QStringLiteral("://"));
        out << "  " << toQString(module.getModuleInfo().getName()) << ": "
            << (prefixes.isEmpty() ? QStringLiteral("(no device or streaming types)") : prefixes.join(QStringLiteral(", "))) << "\n";
    }
    out.flush();
}

std::size_t readSignals(QTextStream& out, const daq::DevicePtr& device)
{
    std::vector<SignalProbe> probes;
    for (const auto& signal : device.getSignalsRecursive())
    {
        const auto snapshot = snapshotSignal(signal);
        out << "  Signal: " << snapshot.name << " (" << snapshot.sampleType;
        if (!snapshot.unit.isEmpty())
            out << ", " << snapshot.unit;
        out << ") " << snapshot.globalId << "\n";

        // Signals without a domain signal are time axes (or cannot be read against time).
        if (!signal.getDomainSignal().assigned())
            continue;

        SignalProbe probe;
        probe.name = snapshot.name;
        try
        {
            probe.reader = daq::StreamReader<double, std::int64_t>(signal);
        }
        catch (const std::exception& e)
        {
            probe.error = QString::fromLocal8Bit(e.what());
        }
        probes.push_back(probe);
    }
    out << "Reading for " << static_cast<int>(ReadDuration.count()) << " s...\n";
    out.flush();

    std::vector<double> values(10000);
    std::vector<std::int64_t> domain(values.size());
    const auto end = std::chrono::steady_clock::now() + ReadDuration;
    while (std::chrono::steady_clock::now() < end)
    {
        for (auto& probe : probes)
        {
            if (!probe.error.isEmpty())
                continue;
            try
            {
                daq::SizeT count = values.size();
                const auto status = probe.reader.readWithDomain(values.data(), domain.data(), &count);
                if (count > 0)
                {
                    if (probe.samples == 0)
                    {
                        probe.first = probe.min = probe.max = values[0];
                        probe.firstTick = domain[0];
                        if (count > 1)
                            probe.step = domain[1] - domain[0];
                    }
                    for (daq::SizeT i = 0; i < count; ++i)
                    {
                        probe.min = std::min(probe.min, values[i]);
                        probe.max = std::max(probe.max, values[i]);
                        if (i == 0 && probe.samples == 0)
                            continue;
                        const std::int64_t jump = domain[i] - (i == 0 ? probe.lastTick : domain[i - 1]);
                        if (jump != probe.step)
                        {
                            ++probe.gaps;
                            if (std::abs(jump) > std::abs(probe.largestJump))
                                probe.largestJump = jump;
                        }
                    }
                    probe.lastTick = domain[count - 1];
                    probe.last = values[count - 1];
                    probe.samples += count;
                }
                if (status.assigned() && !status.getValid())
                    probe.error = QStringLiteral("reader became invalid");
            }
            catch (const std::exception& e)
            {
                probe.error = QString::fromLocal8Bit(e.what());
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    std::size_t withData = 0;
    for (const auto& probe : probes)
    {
        out << "  " << probe.name << ": " << static_cast<qulonglong>(probe.samples) << " samples";
        if (probe.samples > 0)
        {
            ++withData;
            out << ", first " << probe.first << ", last " << probe.last << ", min " << probe.min << ", max " << probe.max << "\n"
                << "    ticks " << static_cast<qlonglong>(probe.firstTick) << " to " << static_cast<qlonglong>(probe.lastTick) << ", step "
                << static_cast<qlonglong>(probe.step) << ", gaps " << static_cast<qulonglong>(probe.gaps) << ", largest jump "
                << static_cast<qlonglong>(probe.largestJump);
        }
        if (!probe.error.isEmpty())
            out << ", error: " << probe.error;
        out << "\n";
    }
    return withData;
}

}  // namespace

int runDiagnose(QTextStream& out, const QString& modulePath, const QString& connectionString, const QString& logFile)
{
    try
    {
        out << "openDAQ SDK " << DaqSession::sdkVersion() << "\n";
        out << "Module path: " << modulePath << "\n";
        out << "Debug log:   " << logFile << "\n";
        out.flush();

        const auto builder = daq::InstanceBuilder();
        builder.setModulePath(modulePath.toStdString());
        builder.setGlobalLogLevel(daq::LogLevel::Debug);
        const auto sink = daq::BasicFileLoggerSink(logFile.toStdString());
        sink.setLevel(daq::LogLevel::Debug);
        builder.addLoggerSink(sink);

        DaqSession session(builder.build());
        printModules(out, session.instance());

        out << "Discovered devices:\n";
        const auto available = session.availableDevices();
        for (const auto& device : available)
            out << "  " << device.name << "  " << device.connectionString << "\n";
        if (available.isEmpty())
            out << "  (none)\n";

        out << "Connecting to " << connectionString << "\n";
        out.flush();
        const auto device = session.addDevice(connectionString);
        out << "Connected: " << toQString(device.getInfo().getConnectionString()) << "\n";

        const auto withData = readSignals(out, device);
        out << "Signals with data: " << static_cast<qulonglong>(withData) << "\n";
        out << (withData > 0 ? "DIAGNOSE PASSED\n" : "DIAGNOSE FAILED: no signal delivered samples\n");
        out.flush();
        return withData > 0 ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        out << "DIAGNOSE FAILED: " << QString::fromLocal8Bit(e.what()) << "\n";
        out.flush();
        return 1;
    }
}

}  // namespace daq_studio
