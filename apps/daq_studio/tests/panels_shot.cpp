// Renders every dashboard panel type with live data from the simulated reference device into a PNG.
// Usage: daq_studio_panels_shot <module-path> <output.png>
#include <QApplication>
#include <QElapsedTimer>
#include <QTimer>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/daq_session.h"
#include "ui/dashboard_page.h"

using namespace daq_studio;

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    if (argc < 3)
        return 2;
    DaqSession session(QString::fromLocal8Bit(argv[1]));
    session.addDevice(QStringLiteral("daqref://device0"));
    ChannelRegistry registry;
    AcquisitionEngine engine;
    registry.refresh(session.devices());
    const auto error = engine.start(registry.deviceChannels());
    if (!error.isEmpty())
        return 3;

    AppContext ctx{&registry, &engine, &session};
    DashboardPage page(ctx);
    page.setColumns(2);
    for (const char* type : {"yt", "numeric", "gauge", "bar", "xy", "fft"})
        page.addPanel(QString::fromLatin1(type));
    page.resize(1300, 1000);
    page.show();

    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, [&]() { page.refresh(); });
    timer.start(50);
    QTimer::singleShot(4000, [&]() {
        page.grab().save(QString::fromLocal8Bit(argv[2]));
        engine.stop();
        app.quit();
    });
    return app.exec();
}
