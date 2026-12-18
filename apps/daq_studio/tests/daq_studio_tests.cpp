// Tests of openDAQ Studio: buffers, channel settings, acquisition, help content and the main window.
// Uses simulated devices only. Set DAQ_STUDIO_SCREENSHOTS to a folder to save pictures of the window.

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSignalSpy>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTranslator>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#include <cmath>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/daq_session.h"
#include "learn/learn_library.h"
#include "ui/channel_table_widget.h"
#include "ui/dashboard_page.h"
#include "ui/learn_controller.h"
#include "ui/learn_panel.h"
#include "ui/main_window.h"
#include "ui/panels.h"
#include "ui/property_panel.h"
#include "ui/recording_panel.h"
#include "ui/theme.h"
#include "ui/yt_plot_widget.h"

using namespace daq_studio;

namespace
{

// A signal whose packets are created by the test, so that samples can be left out on purpose.
struct TestSignal
{
    explicit TestSignal(const daq::ContextPtr& context)
    {
        const auto domainDescriptor = daq::DataDescriptorBuilder()
                                          .setSampleType(daq::SampleType::Int64)
                                          .setRule(daq::LinearDataRule(1, 0))
                                          .setTickResolution(daq::Ratio(1, 1000))
                                          .setUnit(daq::Unit("s", -1, "seconds", "time"))
                                          .setOrigin("1970-01-01T00:00:00Z")
                                          .build();
        const auto valueDescriptor = daq::DataDescriptorBuilder().setSampleType(daq::SampleType::Float64).setUnit(daq::Unit("V")).build();
        domain = daq::SignalWithDescriptor(context, domainDescriptor, nullptr, "time");
        value = daq::SignalWithDescriptor(context, valueDescriptor, nullptr, "value");
        value.setDomainSignal(domain);
    }

    void send(int64_t firstTick, size_t count)
    {
        const auto domainPacket = daq::DataPacket(domain.getDescriptor(), count, firstTick);
        const auto packet = daq::DataPacketWithDomain(domainPacket, value.getDescriptor(), count);
        auto* data = static_cast<double*>(packet.getRawData());
        for (size_t i = 0; i < count; ++i)
            data[i] = static_cast<double>(firstTick + static_cast<int64_t>(i));
        value.sendPacket(packet);
        domain.sendPacket(domainPacket);
    }

    daq::SignalConfigPtr domain, value;
};

DeviceSnapshot fakeDevice(const QString& unit = QStringLiteral("V"))
{
    SignalSnapshot signal;
    signal.name = QStringLiteral("AI0");
    signal.globalId = QStringLiteral("/dev/AI0");
    signal.unit = unit;
    signal.isNumeric = true;
    GroupSnapshot group;
    group.name = QStringLiteral("CH1");
    group.kind = QStringLiteral("channel");
    group.signalList = {signal};
    DeviceSnapshot device;
    device.name = QStringLiteral("Fake");
    device.globalId = QStringLiteral("/dev");
    device.connectionString = QStringLiteral("test://fake");
    device.groups = {group};
    return device;
}

QString modulePath()
{
    return QCoreApplication::applicationDirPath();
}

}  // namespace

class DaqStudioTests : public QObject
{
    Q_OBJECT

private:
    void screenshot(QWidget& widget, const QString& name)
    {
        const QString folder = qEnvironmentVariable("DAQ_STUDIO_SCREENSHOTS");
        if (!folder.isEmpty())
            QVERIFY(widget.grab().save(QDir(folder).filePath(name + QStringLiteral(".png"))));
    }

private Q_SLOTS:
    void init()
    {
        QSettings().clear();
    }

    // ------------------------------------------------------------- buffer
    void bufferStatistics()
    {
        SampleBuffer buffer(100);
        std::vector<double> t, v;
        for (int i = 0; i < 150; ++i)
        {
            t.push_back(i * 0.01);
            v.push_back(i % 2 ? 1.0 : -1.0);
        }
        buffer.append(t.data(), v.data(), t.size());
        QCOMPARE(buffer.size(), size_t(100));  // only the newest samples are kept
        const auto s = buffer.stats(0.0, 10.0);
        QCOMPARE(s.count, size_t(100));
        QCOMPARE(s.min, -1.0);
        QCOMPARE(s.max, 1.0);
        QVERIFY(std::abs(s.mean) < 1e-9);
        QVERIFY(std::abs(s.rms - 1.0) < 1e-9);
    }

    void bufferGaps()
    {
        SampleBuffer buffer(100);
        buffer.addGap(1.0, 1.5);
        buffer.addGap(3.0, 3.1);
        QCOMPARE(buffer.gaps(0.0, 2.0).size(), size_t(1));
        QCOMPARE(buffer.gaps(1.2, 1.3).size(), size_t(1));  // inside the gap
        QCOMPARE(buffer.gaps(0.0, 9.0).size(), size_t(2));
        buffer.clear();
        QVERIFY(buffer.gaps(0.0, 9.0).empty());
    }

    // ----------------------------------------------------------- settings
    void channelSettingsAreRestored()
    {
        QByteArray saved;
        {
            ChannelRegistry registry;
            registry.refresh({fakeDevice()});
            const auto channel = registry.channels().front();
            registry.rename(channel, QStringLiteral("扭力"));
            registry.setUnit(channel, QStringLiteral("Nm"));
            channel->scaleA = 50.0;
            channel->alarmHigh = 12.5;
            channel->alarmEnabled = true;
            channel->tare = 3.0;
            saved = registry.saveSettings();
        }
        ChannelRegistry registry;
        registry.loadSettings(saved);  // before the device is connected
        registry.refresh({fakeDevice()});
        const auto channel = registry.channels().front();
        QCOMPARE(channel->name, QStringLiteral("扭力"));
        QCOMPARE(channel->unit, QStringLiteral("Nm"));
        QCOMPARE(channel->scaleA.load(), 50.0);
        QCOMPARE(channel->alarmHigh.load(), 12.5);
        QVERIFY(channel->alarmEnabled.load());
        QCOMPARE(channel->tare.load(), 0.0);  // belongs to one measurement only
    }

    void channelUnitFollowsDeviceUntilChanged()
    {
        ChannelRegistry registry;
        registry.refresh({fakeDevice(QStringLiteral("V"))});
        const auto channel = registry.channels().front();
        registry.refresh({fakeDevice(QStringLiteral("mV"))});
        QCOMPARE(channel->unit, QStringLiteral("mV"));
        registry.setUnit(channel, QStringLiteral("Nm"));
        registry.refresh({fakeDevice(QStringLiteral("V"))});
        QCOMPARE(channel->unit, QStringLiteral("Nm"));
    }

    void settingsSurviveRemovingTheDevice()
    {
        ChannelRegistry registry;
        registry.refresh({fakeDevice()});
        registry.rename(registry.channels().front(), QStringLiteral("壓力"));
        registry.refresh({});
        QVERIFY(registry.channels().empty());
        registry.refresh({fakeDevice()});
        QCOMPARE(registry.channels().front()->name, QStringLiteral("壓力"));
    }

    void brokenSettingsAreIgnored()
    {
        ChannelRegistry registry;
        registry.loadSettings("not json");
        registry.refresh({fakeDevice()});
        QCOMPARE(registry.channels().front()->scaleA.load(), 1.0);
    }

    // -------------------------------------------------------- acquisition
    void engineFindsGaps()
    {
        DaqSession session(modulePath());
        TestSignal signal(session.instance().getContext());
        const auto channel = std::make_shared<Channel>();
        channel->id = QStringLiteral("test");
        channel->signal = signal.value;

        AcquisitionEngine engine;
        QCOMPARE(engine.start({channel}), QString());
        signal.send(0, 100);
        signal.send(100, 100);
        QTRY_COMPARE(channel->buffer->size(), size_t(200));
        QCOMPARE(channel->gapCount.load(), uint64_t(0));

        signal.send(230, 100);  // 30 samples are missing
        QTRY_COMPARE(channel->buffer->size(), size_t(300));
        QCOMPARE(channel->gapCount.load(), uint64_t(1));
        QCOMPARE(channel->lostSamples.load(), uint64_t(30));
        const auto gaps = channel->buffer->gaps(0.0, 10.0);
        QCOMPARE(gaps.size(), size_t(1));
        QVERIFY(std::abs(gaps[0].second - gaps[0].first - 0.031) < 1e-6);
        engine.stop();
    }

    void engineReportsSilence()
    {
        DaqSession session(modulePath());
        TestSignal signal(session.instance().getContext());
        const auto channel = std::make_shared<Channel>();
        channel->id = QStringLiteral("test");
        channel->signal = signal.value;

        AcquisitionEngine engine;
        QCOMPARE(engine.msSinceLastData(), qint64(-1));  // not running
        QCOMPARE(engine.start({channel}), QString());
        signal.send(0, 100);
        QTRY_COMPARE(channel->buffer->size(), size_t(100));
        QVERIFY(engine.msSinceLastData() < 1000);
        QTest::qWait(700);  // the device says nothing: this is what a lost connection looks like
        QVERIFY(engine.msSinceLastData() >= 600);
        signal.send(100, 100);
        QTRY_COMPARE(channel->buffer->size(), size_t(200));
        QVERIFY(engine.msSinceLastData() < 600);
        engine.stop();
        QCOMPARE(engine.msSinceLastData(), qint64(-1));
    }

    void reachableCheck()
    {
        QVERIFY(DaqSession::isReachable(QStringLiteral("daqref://device0")));  // not a network device
        QVERIFY(DaqSession::isLtConnection(QStringLiteral("daq.lt://169.254.61.22:80/stream")));
        QVERIFY(!DaqSession::isLtConnection(QStringLiteral("daq.nd://192.168.1.10")));
        QVERIFY(!DaqSession::isReachable(QStringLiteral("daq.lt://127.0.0.1:1/stream")));  // nothing listens on port 1
    }

    void engineRestarts()
    {
        DaqSession session(modulePath());
        session.addDevice(QStringLiteral("daqref://device0"));
        ChannelRegistry registry;
        registry.refresh(session.devices());
        const auto channels = registry.deviceChannels();
        QVERIFY(channels.size() >= 2);
        AcquisitionEngine engine;
        for (int run = 0; run < 3; ++run)
        {
            QCOMPARE(engine.start(channels), QString());
            for (const auto& c : channels)
                QTRY_VERIFY_WITH_TIMEOUT(c->buffer->size() > 500, 5000);
            for (const auto& c : channels)
                QCOMPARE(c->gapCount.load(), uint64_t(0));
            engine.stop();
        }
    }

    void propertiesCanBeChanged()
    {
        DaqSession session(modulePath());
        session.addDevice(QStringLiteral("daqref://device0"));
        QString id;
        const auto devices = session.devices();
        for (const auto& group : devices.front().groups)
            if (group.kind == QLatin1String("channel") && id.isEmpty())
                id = group.globalId;
        QVERIFY(!id.isEmpty());

        PropertyPanel panel;
        panel.setSession(&session);
        panel.showComponent(id, {{QStringLiteral("a"), QStringLiteral("b")}});
        auto* amplitude = panel.findChild<QLineEdit*>(QStringLiteral("property_Amplitude"));
        QVERIFY(amplitude);
        amplitude->setText(QStringLiteral("3.5"));
        Q_EMIT amplitude->editingFinished();
        const auto value = [&](const QString& name)
        {
            for (const auto& p : session.properties(id))
                if (p.name == name)
                    return p.value.toDouble();
            return std::nan("");
        };
        QCOMPARE(value(QStringLiteral("Amplitude")), 3.5);

        QSignalSpy messages(&panel, &PropertyPanel::message);
        QCoreApplication::processEvents();
        amplitude = panel.findChildren<QLineEdit*>(QStringLiteral("property_Amplitude")).last();
        amplitude->setText(QStringLiteral("abc"));
        Q_EMIT amplitude->editingFinished();
        QCOMPARE(messages.count(), 1);
        QCOMPARE(value(QStringLiteral("Amplitude")), 3.5);

        auto* waveform = panel.findChildren<QComboBox*>(QStringLiteral("property_Waveform")).last();
        QVERIFY(waveform->count() > 1);
        waveform->setCurrentIndex(1);
        Q_EMIT waveform->activated(1);
        QCOMPARE(value(QStringLiteral("Waveform")), 1.0);
    }

    // --------------------------------------------------------------- language
    void englishTranslation()
    {
        QTranslator translator;
        if (!translator.load(QStringLiteral("daq_studio_en"), QCoreApplication::applicationDirPath() + QStringLiteral("/translations")))
            QSKIP("daq_studio_en.qm was not built (Qt LinguistTools missing)");
        QCoreApplication::installTranslator(&translator);
        QCOMPARE(QObject::tr("使用者已存在"), QStringLiteral("The user already exists"));
        QCOMPARE(QCoreApplication::translate("daq_studio::MainWindow", "即時"), QStringLiteral("Live"));
        QCoreApplication::removeTranslator(&translator);
        QCOMPARE(QObject::tr("使用者已存在"), QStringLiteral("使用者已存在"));
    }

    // --------------------------------------------------------------- help
    void topicsAreComplete()
    {
        const auto& library = LearnLibrary::instance();
        QVERIFY(library.topics().size() >= 12);
        for (const auto& topic : library.topics())
        {
            const auto id = topic.id.toUtf8();
            const char* context = id.constData();
            QVERIFY2(!topic.title.isEmpty() && topic.markdown.size() > 100, context);
            QVERIFY2(!topic.sources.isEmpty() || !topic.example.isEmpty(), context);
            for (const auto& source : topic.sources)
            {
                const QString code = LearnLibrary::sourceCode(source);
                QVERIFY2(code.size() > 40, QString((source.file + QLatin1Char('#') + source.fragment)).toUtf8().constData());
                QVERIFY2(!code.contains(QLatin1String("[learn:")) && !code.contains(QLatin1String("[/learn:")), context);
            }
            for (const auto& related : topic.related)
                QVERIFY2(library.topic(related).valid(), QString(related).toUtf8().constData());
            if (topic.example.isEmpty())
                continue;
            for (const auto& code : {LearnLibrary::cppExample(topic), LearnLibrary::pythonExample(topic)})
            {
                QVERIFY2(code.size() > 100, context);
                QVERIFY2(!code.contains(QLatin1String("@param")), context);
            }
        }
    }

    void exampleUsesTheParameters()
    {
        for (const auto& topic : LearnLibrary::instance().topics())
        {
            for (const auto& parameter : topic.parameters)
            {
                const QString value = parameter.name == QLatin1String("connection") ? QStringLiteral("daq.lt://1.2.3.4:80/stream") : QStringLiteral("7654");
                const LearnValues values{{parameter.name, value}};
                const auto id = (topic.id + QLatin1Char('/') + parameter.name).toUtf8();
                const char* context = id.constData();
                QVERIFY2(LearnLibrary::cppExample(topic, values).contains(value), context);
                QVERIFY2(LearnLibrary::pythonExample(topic, values).contains(value), context);
            }
        }
        // Text that would break the program
        const auto topic = LearnLibrary::instance().topic(QStringLiteral("acquisition"));
        QVERIFY(LearnLibrary::cppExample(topic, {{QStringLiteral("connection"), QStringLiteral("a\"b")}}).contains(QLatin1String("\"a\\\"b\"")));
        QCOMPARE(LearnLibrary::cppExample(topic, {{QStringLiteral("seconds"), QStringLiteral("abc")}}), LearnLibrary::cppExample(topic));
    }

    void exportProject()
    {
        QTemporaryDir dir;
        const auto topic = LearnLibrary::instance().topic(QStringLiteral("acquisition"));
        const QString folder = dir.filePath(QStringLiteral("project"));
        QCOMPARE(LearnLibrary::exportProject(topic, {{QStringLiteral("seconds"), QStringLiteral("4")}}, folder), QString());
        for (const char* file : {"main.cpp", "main.py", "CMakeLists.txt", "README.md", "utf8_console.cpp"})
            QVERIFY2(QFile::exists(QDir(folder).filePath(QString::fromLatin1(file))), file);
        QVERIFY(!LearnLibrary::exportProject(topic, {}, folder).isEmpty());  // does not overwrite
    }

    void examplesRunInThePanel()
    {
        LearnPanel panel;
        panel.showTopic(QStringLiteral("acquisition"));
        panel.setParameter(QStringLiteral("seconds"), QStringLiteral("1"));
        QSignalSpy finished(&panel, &LearnPanel::exampleFinished);
        panel.runExample();
        QVERIFY(finished.wait(30000));
        QVERIFY2(finished.first().first().toInt() == 0, QString(panel.output()).toUtf8().constData());
        QVERIFY2(panel.output().contains(QLatin1String("AI0")), QString(panel.output()).toUtf8().constData());
    }


    // ------------------------------------------------------------- project file
    void projectRoundTrip()
    {
        QTemporaryDir folder;
        const QString path = QDir(folder.path()).filePath(QStringLiteral("test.daqproj"));
        {
            MainWindow window(modulePath());
            window.connectTo(QStringLiteral("daqref://device0"));
            auto channels = window.registry().channels();
            QVERIFY(channels.size() >= 2);
            channels[0]->name = QStringLiteral("Renamed");
            channels[0]->alarmEnabled = true;
            channels[0]->alarmLow = -2.0;
            channels[0]->alarmHigh = 3.0;
            auto math = window.registry().addMathChannel(QStringLiteral("Sum"));
            math->mathExpression = QStringLiteral("a + b");
            math->mathInputs = QStringList{channels[0]->id, channels[1]->id};
            math->mathFilterType = QStringLiteral("lowpass");
            math->unit = QStringLiteral("V");
            window.registry().notifySettingsChanged();
            window.addDashboardTab();
            QVERIFY(window.saveProjectFile(path).isEmpty());
        }
        QSettings().clear();  // the second window must get everything from the project file
        MainWindow window(modulePath());
        QVERIFY2(window.loadProjectFile(path).isEmpty(), "load failed");
        bool foundMath = false, foundRenamed = false;
        for (const auto& c : window.registry().channels())
        {
            if (c->isMath && c->name == QStringLiteral("Sum"))
            {
                foundMath = true;
                QCOMPARE(c->mathExpression, QStringLiteral("a + b"));
                QCOMPARE(c->mathInputs.size(), qsizetype(2));
                QCOMPARE(c->mathFilterType, QStringLiteral("lowpass"));
            }
            if (c->name == QStringLiteral("Renamed"))
            {
                foundRenamed = true;
                QVERIFY(c->alarmEnabled);
                QCOMPARE(c->alarmHigh.load(), 3.0);
            }
        }
        QVERIFY(foundMath);
        QVERIFY(foundRenamed);
        QCOMPARE(window.findChildren<DashboardPage*>().size(), qsizetype(2));

        QVERIFY(!window.loadProjectFile(QDir(folder.path()).filePath(QStringLiteral("missing.daqproj"))).isEmpty());
    }

    // ------------------------------------------------------------- window
    void everyPartHasATopic()
    {
        MainWindow window(modulePath());
        window.connectTo(QStringLiteral("daqref://device0"));
        window.resize(1440, 900);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* learn = window.learnController();
        const auto topicOf = [&](QWidget* widget) { return learn->requestAt(widget, widget->mapToGlobal(widget->rect().center())).topic; };

        QCOMPARE(topicOf(window.findChild<QTreeWidget*>()), QStringLiteral("device-tree"));
        QCOMPARE(topicOf(window.findChild<PropertyPanel*>()), QStringLiteral("properties"));
        QCOMPARE(topicOf(window.findChild<YtPanel*>()), QStringLiteral("plot"));
        QCOMPARE(topicOf(window.findChild<RecordingPanel*>()), QStringLiteral("recording"));
        QCOMPARE(topicOf(window.findChild<NumericPanel*>()), QStringLiteral("numeric"));
        for (auto* button : window.findChild<QToolBar*>()->findChildren<QToolButton*>())
            QVERIFY(LearnLibrary::instance().topic(topicOf(button)).valid());

        // The example of the second channel uses that channel
        auto* table = window.findChild<ChannelTableWidget*>()->findChild<QTableWidget*>();
        QVERIFY(table->rowCount() >= 2);
        const auto cell = table->visualItemRect(table->item(1, 1)).center();
        const auto request = learn->requestAt(table->viewport(), table->viewport()->mapToGlobal(cell));
        QCOMPARE(request.topic, QStringLiteral("channel-table"));
        QCOMPARE(request.values.value(QStringLiteral("connection")), QStringLiteral("daqref://device0"));
        QCOMPARE(request.values.value(QStringLiteral("signal")), QStringLiteral("AI1"));

        // So does the lower of the two graphs
        auto* plot = window.findChild<YtPanel*>();
        QTest::qWait(200);
        auto* graph = window.findChild<YtPlotWidget*>();
        const auto lower = learn->requestAt(graph, graph->mapToGlobal(QPoint(graph->width() / 2, graph->height() * 3 / 4)));
        QCOMPARE(lower.values.value(QStringLiteral("signal")), QStringLiteral("AI1"));

        // The button in the panel header
        window.explain(QStringLiteral("overview"));
        for (auto* button : plot->findChildren<QToolButton*>())
            if (button->toolTip().contains(QStringLiteral("說明")))
                button->click();
        QCOMPARE(window.learnPanel()->currentTopic(), QStringLiteral("plot"));
        window.explain(QStringLiteral("overview"));

        // The context menu ends with "explain", which opens the panel
        QMenu menu;
        QVERIFY(learn->buildMenu(menu, plot, plot->mapToGlobal(plot->rect().center())));
        QVERIFY(menu.actions().last()->text().contains(QStringLiteral("說明")));
        menu.actions().last()->trigger();
        QCOMPARE(window.learnPanel()->currentTopic(), QStringLiteral("plot"));
        QVERIFY(window.learnPanel()->isVisible());
    }

    void explainModeOpensTopicInsteadOfClicking()
    {
        MainWindow window(modulePath());
        window.connectTo(QStringLiteral("daqref://device0"));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* learn = window.learnController();
        QToolButton* start = nullptr;
        for (auto* button : window.findChild<QToolBar*>()->findChildren<QToolButton*>())
            if (button->text().contains(QStringLiteral("開始擷取")))
                start = button;
        QVERIFY(start);

        learn->setExplainMode(true);
        QTest::mouseClick(start, Qt::LeftButton);
        QVERIFY(!window.engine().running());
        QCOMPARE(window.learnPanel()->currentTopic(), QStringLiteral("acquisition"));
        QTest::keyClick(&window, Qt::Key_Escape);
        QVERIFY(!learn->explainMode());
        QTest::mouseClick(start, Qt::LeftButton);
        QVERIFY(window.engine().running());
    }

    void editsInTheTableAreKept()
    {
        {
            MainWindow window(modulePath());
            window.connectTo(QStringLiteral("daqref://device0"));
            auto* table = window.findChild<ChannelTableWidget*>()->findChild<QTableWidget*>();
            table->item(0, 1)->setText(QStringLiteral("扭力"));
            table->item(0, 3)->setText(QStringLiteral("Nm"));
            table->item(0, 5)->setText(QStringLiteral("abc"));  // not a number: the old value stays
            QCOMPARE(table->item(0, 5)->text(), QStringLiteral("1"));
            window.close();
        }
        MainWindow window(modulePath());
        window.connectTo(QStringLiteral("daqref://device0"));
        QCOMPARE(window.registry().channels().front()->name, QStringLiteral("扭力"));
        QCOMPARE(window.registry().channels().front()->unit, QStringLiteral("Nm"));
    }

    void pictures()
    {
        for (const bool dark : {false, true})
        {
            Theme::instance().apply(dark);
            const QString suffix = dark ? QStringLiteral("_dark") : QStringLiteral("_light");
            MainWindow window(modulePath());
            window.resize(1440, 900);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            screenshot(window, QStringLiteral("welcome") + suffix);
            window.connectTo(QStringLiteral("daqref://device0"));
            window.startAcquisition();
            QTest::qWait(3000);
            screenshot(window, QStringLiteral("live") + suffix);
            window.explain(QStringLiteral("acquisition"));
            QTest::qWait(300);
            screenshot(window, QStringLiteral("explain") + suffix);
            window.learnPanel()->showTab(LearnPanel::Example);
            QSignalSpy finished(window.learnPanel(), &LearnPanel::exampleFinished);
            window.learnPanel()->runExample();
            QVERIFY(finished.wait(30000));
            screenshot(window, QStringLiteral("example") + suffix);
            window.learnPanel()->showTab(LearnPanel::Source);
            QTest::qWait(100);
            screenshot(window, QStringLiteral("source") + suffix);
            window.resize(900, 620);
            QTest::qWait(300);
            screenshot(window, QStringLiteral("small") + suffix);
            QVERIFY(window.engine().running());
        }
        Theme::instance().apply(false);
    }
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("openDAQ Studio Tests"));
    QApplication::setOrganizationName(QStringLiteral("openDAQ Studio Tests"));
    // Own settings file: the settings of the user are not touched
    QTemporaryDir settingsFolder;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsFolder.path());
    Theme::instance().apply(false);
    DaqStudioTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "daq_studio_tests.moc"
