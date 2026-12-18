// openDAQ Studio entry point.
//
//   daq_studio               start the GUI
//   daq_studio --self-test   headless check: create an openDAQ instance, add a
//                            simulated device, print its channels, exit 0 on success
//   daq_studio --diagnose <connection-string>
//                            headless troubleshooting: list modules and discovered
//                            devices, connect, read data from every signal

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QSettings>
#include <QTranslator>
#include <QTextStream>

#include <cstdio>
#include <exception>

#ifdef _WIN32
#include <windows.h>
#endif

#include "core/daq_session.h"
#include "core/diagnostics.h"
#include "core/user_store.h"
#include "ui/main_window.h"
#include "ui/user_dialogs.h"
#include "ui/theme.h"

namespace
{

QString defaultModulePath()
{
    // openDAQ modules (*.module.dll / *.module.so) are built next to the executable.
    return QCoreApplication::applicationDirPath();
}

// opendaq_studio.exe is a GUI program; show text output in the console it was started from.
// Output that is redirected to a file or pipe is left alone.
void attachParentConsole()
{
#ifdef _WIN32
    const DWORD type = GetFileType(GetStdHandle(STD_OUTPUT_HANDLE));
    if (type == FILE_TYPE_DISK || type == FILE_TYPE_PIPE)
        return;
    if (AttachConsole(ATTACH_PARENT_PROCESS))
    {
        FILE* unused = nullptr;
        freopen_s(&unused, "CONOUT$", "w", stdout);
    }
#endif
}

int runSelfTest(const QString& modulePath, const QString& connectionString)
{
    QTextStream out(stdout);
    try
    {
        out << "openDAQ Studio " << DAQ_STUDIO_VERSION << " self-test\n";
        out << "openDAQ SDK " << daq_studio::DaqSession::sdkVersion() << "\n";
        out << "Module path: " << modulePath << "\n";
        out.flush();

        daq_studio::DaqSession session(modulePath);
        session.addDevice(connectionString);

        int channelCount = 0;
        int signalCount = 0;
        for (const auto& device : session.devices())
        {
            out << "Device: " << device.name << " [" << device.connectionString << "]\n";
            for (const auto& group : device.groups)
            {
                if (group.kind == QLatin1String("channel"))
                    ++channelCount;
                out << "  " << group.kind << ": " << group.name << "\n";
                for (const auto& signal : group.signalList)
                {
                    out << "    Signal: " << signal.name << " (" << signal.sampleType;
                    if (!signal.unit.isEmpty())
                        out << ", " << signal.unit;
                    if (signal.isDomainSignal)
                        out << ", domain";
                    out << ")\n";
                    if (!signal.isDomainSignal)
                        ++signalCount;
                }
            }
        }
        out << "Channels found: " << channelCount << ", signals: " << signalCount << "\n";
        const bool passed = channelCount > 0 || signalCount > 0;
        out << (passed ? "SELF-TEST PASSED\n" : "SELF-TEST FAILED: no channels or signals\n");
        out.flush();
        return passed ? 0 : 1;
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
    QApplication::setApplicationName(QStringLiteral("openDAQ Studio"));
    QApplication::setApplicationVersion(QStringLiteral(DAQ_STUDIO_VERSION));
    QApplication::setOrganizationName(QStringLiteral("openDAQ Studio"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("openDAQ Studio - measurement software based on openDAQ"));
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
    QCommandLineOption diagnoseOption(QStringLiteral("diagnose"),
                                      QStringLiteral("List modules and devices, connect, read every signal and exit."),
                                      QStringLiteral("connection-string"));
    QCommandLineOption logFileOption(QStringLiteral("log-file"),
                                     QStringLiteral("openDAQ debug log written by --diagnose (default: temp folder)."),
                                     QStringLiteral("file"),
                                     QDir::temp().filePath(QStringLiteral("daq_studio_diagnose.log")));
    QCommandLineOption startOption(QStringLiteral("start"), QStringLiteral("Start acquisition right after connecting."));
    QCommandLineOption languageOption(QStringLiteral("language"), QStringLiteral("User interface language: zh_TW (default) or en."), QStringLiteral("code"));
    QCommandLineOption explainOption(QStringLiteral("explain"),
                                     QStringLiteral("Open this help topic, e.g. overview or add-device."),
                                     QStringLiteral("topic"));
    parser.addOptions({languageOption, explainOption, startOption, selfTestOption, modulePathOption, deviceOption, connectOption, diagnoseOption, logFileOption});
    parser.process(app);

    const QString modulePath = parser.isSet(modulePathOption) ? parser.value(modulePathOption) : defaultModulePath();

    if (parser.isSet(selfTestOption))
    {
        attachParentConsole();
        return runSelfTest(modulePath, parser.value(deviceOption));
    }
    if (parser.isSet(diagnoseOption))
    {
        attachParentConsole();
        QTextStream out(stdout);
        return daq_studio::runDiagnose(out, modulePath, parser.value(diagnoseOption), parser.value(logFileOption));
    }

    // User interface language: Traditional Chinese (the language of the source texts) or English (translation file).
    QTranslator translator;
    const QString language = parser.isSet(languageOption) ? parser.value(languageOption) : QSettings().value(QStringLiteral("language"), QStringLiteral("zh_TW")).toString();
    if (language.startsWith(QLatin1String("en")) &&
        translator.load(QStringLiteral("daq_studio_en"), QCoreApplication::applicationDirPath() + QStringLiteral("/translations")))
        QCoreApplication::installTranslator(&translator);

    daq_studio::Theme::instance().apply(QSettings().value(QStringLiteral("darkTheme"), false).toBool());
    daq_studio::UserStore users(daq_studio::UserStore::defaultPath());
    std::optional<daq_studio::UserInfo> user;
    if (users.hasUsers() && !parser.isSet(selfTestOption))
    {
        user = daq_studio::runLoginDialog(users);
        if (!user)
            return 0;
    }
    daq_studio::MainWindow window(modulePath);
    window.setUserStore(&users);
    window.setCurrentUser(user);
    window.show();
    for (const auto& connection : parser.values(connectOption))
        window.connectTo(connection);
    if (parser.isSet(startOption))
        window.startAcquisition();
    if (parser.isSet(explainOption))
        window.explain(parser.value(explainOption));
    return app.exec();
}
