// DAQ Studio entry point.
//
//   daq_studio               start the GUI
//   daq_studio --self-test   headless check: create an openDAQ instance, add a
//                            simulated device, print its channels, exit 0 on success

#include <QApplication>
#include <QCommandLineParser>
#include <QTextStream>

#include <cstdio>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#endif

#include "core/daq_session.h"
#include "ui/main_window.h"

namespace
{

QString defaultModulePath()
{
    // openDAQ modules (*.module.dll / *.module.so) are built next to the executable.
    return QCoreApplication::applicationDirPath();
}

int runSelfTest(const QString& modulePath, const QString& connectionString)
{
    QTextStream out(stdout);
    try
    {
        out << "DAQ Studio " << DAQ_STUDIO_VERSION << " self-test\n";
        out << "openDAQ SDK " << daq_studio::DaqSession::sdkVersion() << "\n";
        out << "Module path: " << modulePath << "\n";
        out.flush();

        daq_studio::DaqSession session(modulePath);
        session.addDevice(connectionString);

        int channelCount = 0;
        for (const auto& device : session.devices())
        {
            out << "Device: " << device.name << " [" << device.connectionString << "]\n";
            for (const auto& channel : device.channels)
            {
                ++channelCount;
                out << "  Channel: " << channel.name << "\n";
                for (const auto& signal : channel.signalList)
                {
                    out << "    Signal: " << signal.name << " (" << signal.sampleType;
                    if (!signal.unit.isEmpty())
                        out << ", " << signal.unit;
                    if (signal.isDomainSignal)
                        out << ", domain";
                    out << ")\n";
                }
            }
        }
        out << "Channels found: " << channelCount << "\n";
        out << (channelCount > 0 ? "SELF-TEST PASSED\n" : "SELF-TEST FAILED: no channels\n");
        out.flush();
        return channelCount > 0 ? 0 : 1;
    }
    catch (const std::exception& e)
    {
        out << "SELF-TEST FAILED: " << e.what() << "\n";
        out.flush();
        return 1;
    }
}

}  // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("DAQ Studio"));
    QApplication::setApplicationVersion(QStringLiteral(DAQ_STUDIO_VERSION));
    QApplication::setOrganizationName(QStringLiteral("DAQ Studio"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("DAQ Studio - measurement software based on openDAQ"));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption selfTestOption(QStringLiteral("self-test"),
                                      QStringLiteral("Add a simulated device, list its channels and exit."));
    QCommandLineOption modulePathOption(QStringLiteral("module-path"),
                                        QStringLiteral("Folder with openDAQ modules (default: executable folder)."),
                                        QStringLiteral("path"));
    QCommandLineOption deviceOption(QStringLiteral("device"),
                                    QStringLiteral("Connection string used by --self-test (default: daqref://device0)."),
                                    QStringLiteral("connection-string"),
                                    QStringLiteral("daqref://device0"));
    QCommandLineOption connectOption(QStringLiteral("connect"),
                                     QStringLiteral("Connect to this device when the window opens (can be repeated)."),
                                     QStringLiteral("connection-string"));
    parser.addOptions({selfTestOption, modulePathOption, deviceOption, connectOption});
    parser.process(app);

    const QString modulePath = parser.isSet(modulePathOption) ? parser.value(modulePathOption) : defaultModulePath();

    if (parser.isSet(selfTestOption))
    {
#ifdef _WIN32
        // daq_studio.exe is a GUI program; show self-test output in the console it was started from.
        if (AttachConsole(ATTACH_PARENT_PROCESS))
        {
            FILE* unused = nullptr;
            freopen_s(&unused, "CONOUT$", "w", stdout);
        }
#endif
        return runSelfTest(modulePath, parser.value(deviceOption));
    }

    daq_studio::MainWindow window(modulePath);
    window.show();
    for (const auto& connection : parser.values(connectOption))
        window.connectTo(connection);
    return app.exec();
}
