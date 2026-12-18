// Takes the screenshots for the user manual from the real program, driven by a script, with the simulated devices.
// Red frames with numbers mark the parts the manual talks about.
// Usage: daq_studio_manual_shots <module-path> <output-folder> [en]
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QLineEdit>
#include <QMap>
#include <QMenu>
#include <QMenuBar>
#include <QAction>
#include <QPainter>
#include <QPushButton>
#include <functional>
#include <QSettings>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QTranslator>
#include <QToolBar>
#include <QToolButton>

#include "core/alarm_monitor.h"
#include "core/channel_registry.h"
#include "core/report_writer.h"
#include "core/user_store.h"
#include "ui/channel_table_widget.h"
#include "ui/dashboard_page.h"
#include "ui/main_window.h"
#include "ui/math_dialog.h"
#include "ui/playback_page.h"
#include "ui/recording_panel.h"
#include "ui/sequence_panel.h"
#include "ui/theme.h"
#include "ui/user_dialogs.h"
#include "ui/yt_plot_widget.h"

using namespace daq_studio;

namespace
{
struct Mark
{
    QWidget* widget = nullptr;
    QRect rect;  // used when widget is null (coordinates of the grabbed widget)
    int number = 0;
};

QString outDir;

QPixmap annotated(QWidget* base, const std::vector<Mark>& marks)
{
    QPixmap pix = base->grab();
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    for (const auto& m : marks)
    {
        QRect r = m.rect;
        if (m.widget)
            r = QRect(m.widget->mapTo(base, QPoint(0, 0)), m.widget->size());
        r = r.adjusted(-2, -2, 2, 2);
        p.setPen(QPen(QColor(0xe5, 0x39, 0x35), 3));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r, 5, 5);
        const int d = 26;
        QRect badge(r.left() - 4, r.top() - d / 2, d, d);
        badge.moveLeft(std::max(2, badge.left()));
        badge.moveTop(std::max(2, badge.top()));
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(0xe5, 0x39, 0x35));
        p.drawEllipse(badge);
        p.setPen(Qt::white);
        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(11);
        p.setFont(f);
        p.drawText(badge, Qt::AlignCenter, QString::number(m.number));
    }
    return pix;
}

void save(const QString& name, QWidget* base, const std::vector<Mark>& marks = {})
{
    const QString path = QDir(outDir).filePath(name + QStringLiteral(".png"));
    annotated(base, marks).save(path);
    printf("shot %s\n", qPrintable(path));
}

QAction* findAction(QWidget* root, const QString& text)
{
    // the Chinese text or its English translation
    static const QMap<QString, QString> english{{QStringLiteral("新增裝置"), QStringLiteral("Add device")}, {QStringLiteral("顯示選項"), QStringLiteral("Display options")}};
    for (auto* a : root->findChildren<QAction*>())
    {
        const QString t = a->text().remove(QLatin1Char('&'));
        if (t.startsWith(text) || t.startsWith(english.value(text, QStringLiteral("\x01"))))
            return a;
    }
    return nullptr;
}

// Runs `fn` while a modal dialog is open (called from the dialog's event loop), then closes the dialog.
void withModal(const std::function<void(QWidget*)>& fn, const std::function<void()>& open)
{
    QTimer::singleShot(900, [fn] {
        if (auto* w = QApplication::activeModalWidget())
        {
            fn(w);
            w->close();
        }
    });
    open();
}

QDockWidget* dock(MainWindow& w, const char* name)
{
    return w.findChild<QDockWidget*>(QString::fromLatin1(name));
}

void raiseDock(MainWindow& w, const char* name)
{
    if (auto* d = dock(w, name))
        d->raise();
    QTest::qWait(300);
}
}  // namespace

int main(int argc, char** argv)
{
    if (argc < 3)
        return 2;
    QTemporaryDir settingsDir;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsDir.path());
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("manual"));
    QApplication::setApplicationName(QStringLiteral("manual"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    QTranslator translator;
    if (argc > 3 && QString::fromLocal8Bit(argv[3]).startsWith(QLatin1String("en")))
    {
        if (!translator.load(QStringLiteral("daq_studio_en"), QString::fromLocal8Bit(argv[1]) + QStringLiteral("/translations")))
            return 3;
        QCoreApplication::installTranslator(&translator);
    }
    outDir = QString::fromLocal8Bit(argv[2]);
    QDir().mkpath(outDir);
    QTemporaryDir recordings;
    QSettings().setValue(QStringLiteral("recording/folder"), recordings.path());
    Theme::instance().apply(false);

    MainWindow w(QString::fromLocal8Bit(argv[1]));
    w.resize(1480, 920);
    w.show();
    QTest::qWait(800);
    auto* toolbar = w.findChild<QToolBar*>(QStringLiteral("mainToolbar"));

    // 01 start page
    save(QStringLiteral("01_welcome"), &w, {{toolbar, {}, 1}, {dock(w, "deviceDock"), {}, 2}});

    // 02 add-device dialog
    withModal([](QWidget* d) { QTest::qWait(500); save(QStringLiteral("02_add_device"), d, {}); },
              [&] { if (auto* a = findAction(&w, QStringLiteral("新增裝置"))) a->trigger(); });

    // connect, acquire
    w.connectTo(QStringLiteral("daqref://device0"));
    QTest::qWait(500);
    w.startAcquisition();
    QTest::qWait(4000);
    save(QStringLiteral("03_live"), &w,
         {{toolbar, {}, 1}, {dock(w, "deviceDock"), {}, 2}, {dock(w, "channelDock"), {}, 3}, {w.findChild<DashboardPage*>(), {}, 4}});

    // panels
    for (const char* type : {"gauge", "bar", "xy", "fft", "numeric"})
        QMetaObject::invokeMethod(&w, "addPanelToCurrentPage", Q_ARG(QString, QString::fromLatin1(type)));
    QTest::qWait(3000);
    save(QStringLiteral("04_panels"), &w);

    // channel table
    raiseDock(w, "channelDock");
    auto* table = w.findChild<ChannelTableWidget*>();
    save(QStringLiteral("05_channel_table"), table, {});

    // recording
    raiseDock(w, "recordDock");
    auto* rec = w.findChild<RecordingPanel*>();
    save(QStringLiteral("06_recording_panel"), rec, {});
    if (auto* a = rec->findChildren<QPushButton*>().isEmpty() ? nullptr : rec->findChildren<QPushButton*>().last())
        a->click();  // start
    QTest::qWait(3500);
    save(QStringLiteral("07_recording_running"), &w, {{dock(w, "recordDock"), {}, 1}});
    if (auto* a = rec->findChildren<QPushButton*>().last())
        a->click();  // stop
    QTest::qWait(500);
    QStringList files = QDir(recordings.path()).entryList({QStringLiteral("*.csv")}, QDir::Files);
    if (!files.isEmpty())
    {
        w.openRecordingFile(QDir(recordings.path()).filePath(files.first()));
        QTest::qWait(800);
        if (auto* page = w.findChild<PlaybackPage*>())
        {
            auto* plot = page->plot();
            plot->placeCursor(false, plot->width() * 0.3);
            plot->placeCursor(true, plot->width() * 0.6);
            QTest::qWait(400);
            save(QStringLiteral("08_playback"), &w, {{plot, {}, 1}});
        }
    }

    // math channel dialog
    withModal([](QWidget* d) { save(QStringLiteral("09_math_dialog"), d, {}); },
              [&] { QMetaObject::invokeMethod(&w, "addMathChannel"); });

    // alarms: set limits, wait for events
    for (const auto& c : w.registry().deviceChannels())
    {
        c->alarmEnabled = true;
        c->alarmLow = -0.5;
        c->alarmHigh = 0.5;
    }
    w.registry().notifySettingsChanged();
    QTest::qWait(3000);
    raiseDock(w, "alarmDock");
    save(QStringLiteral("10_alarms"), &w, {{dock(w, "alarmDock"), {}, 1}});

    // test sequence
    raiseDock(w, "sequenceDock");
    auto* seq = w.findChild<SequencePanel*>();
    std::vector<SequenceStep> steps;
    const auto first = w.registry().deviceChannels().front();
    SequenceStep wait; wait.type = SequenceStep::Type::Wait; wait.seconds = 1; steps.push_back(wait);
    SequenceStep range; range.type = SequenceStep::Type::CheckRange; range.channelId = first->id; range.min = -50; range.max = 50; range.seconds = 1; steps.push_back(range);
    SequenceStep mean; mean.type = SequenceStep::Type::CheckMean; mean.channelId = first->id; mean.min = 100; mean.max = 200; mean.seconds = 1; steps.push_back(mean);
    seq->setSteps(steps);
    save(QStringLiteral("11_sequence_editor"), &w, {{dock(w, "sequenceDock"), {}, 1}});
    if (auto* run = seq->findChildren<QPushButton*>().last())
        run->click();
    QTest::qWait(4500);
    save(QStringLiteral("12_sequence_result"), &w, {{dock(w, "sequenceDock"), {}, 1}});

    // report dialog
    withModal([](QWidget* d) { save(QStringLiteral("13_report_dialog"), d, {}); },
              [&] { QMetaObject::invokeMethod(&w, "exportReport"); });

    // users
    {
        QTemporaryDir dir;
        UserStore store(dir.filePath(QStringLiteral("users.json")));
        store.addUser(QStringLiteral("admin"), QStringLiteral("admin123"), Role::Admin);
        store.addUser(QStringLiteral("tech"), QStringLiteral("tech1234"), Role::Engineer);
        store.addUser(QStringLiteral("operator1"), QStringLiteral("op123456"), Role::Operator);
        withModal([](QWidget* d) { save(QStringLiteral("14_users"), d, {}); }, [&] { UserManagerDialog dlg(store, QStringLiteral("admin"), &w); dlg.exec(); });
        withModal([](QWidget* d) { save(QStringLiteral("15_login"), d, {}); }, [&] { runLoginDialog(store, &w); });
    }

    // file menu and options
    if (auto* menu = w.menuBar()->findChildren<QMenu*>().value(0))
    {
        menu->popup(w.mapToGlobal(QPoint(10, 30)));
        QTest::qWait(400);
        menu->grab().save(QDir(outDir).filePath(QStringLiteral("16_file_menu.png")));
        menu->close();
    }
    withModal([](QWidget* d) { save(QStringLiteral("17_options"), d, {}); }, [&] { if (auto* a = findAction(&w, QStringLiteral("顯示選項"))) a->trigger(); });

    // learn panel
    w.explain(QStringLiteral("recording"));
    QTest::qWait(1200);
    save(QStringLiteral("18_explain"), &w, {{dock(w, "learnDock"), {}, 1}});

    // sample PDF report (for the manual)
    {
        ReportData data;
        data.title = QStringLiteral("openDAQ Studio 範例報表");
        data.operatorName = QStringLiteral("tech");
        data.alarmLines << QStringLiteral("AI0：超過上限 3 次（最大 5.01 V）、低於下限 2 次（最小 -5.02 V）");
        data.hasSequence = true;
        data.sequenceLines << QStringLiteral("PASS  等待 1 秒") << QStringLiteral("FAIL  AI0 平均值");
        data.sequencePassed = false;
        writeReportPdf(QDir(outDir).filePath(QStringLiteral("sample_report.pdf")), data);
    }

    w.engine().stop();
    return 0;
}
