// Goes through the features of openDAQ Studio the way a user does: menu entries, dialogs, tables and buttons of the
// real main window. Runs with the simulated device by default, or with a real one:
//   DAQ_STUDIO_TEST_DEVICE   connection string, e.g. daq.lt://192.168.0.10/stream
//   DAQ_STUDIO_TEST_CHANNEL  text in the name of a channel that carries a 10 Hz sine
//   DAQ_STUDIO_TEST_OUTPUT   folder for pictures, recordings and reports (default: temporary)
// Settings and users are kept in temporary files; those of the user are not touched.
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDesktopServices>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDockWidget>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMenuBar>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSettings>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableView>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTranslator>
#include <QUuid>
#include <QtTest>

#include <cmath>

#include "core/acquisition_engine.h"
#include "core/channel_registry.h"
#include "core/file_reader.h"
#include "core/hdf5_io.h"
#include "core/user_store.h"
#include "ui/alarm_panel.h"
#include "ui/app_options.h"
#include "ui/channel_table_widget.h"
#include "ui/dashboard_page.h"
#include "ui/learn_controller.h"
#include "ui/learn_panel.h"
#include "ui/main_window.h"
#include "ui/panels.h"
#include "ui/panels_extra.h"
#include "ui/playback_page.h"
#include "ui/property_panel.h"
#include "ui/recording_panel.h"
#include "ui/sequence_panel.h"
#include "ui/theme.h"
#include "ui/yt_plot_widget.h"

using namespace daq_studio;

// Takes the place of the browser: remembers the files that the program wants to open
class OpenedFiles : public QObject
{
    Q_OBJECT
public Q_SLOTS:
    void open(const QUrl& url) { files << QFileInfo(url.toLocalFile()).fileName(); }

public:
    QStringList files;
};

class FeatureCheck : public QObject
{
    Q_OBJECT

    enum Column
    {
        ColName = 1,
        ColUnit = 3,
        ColScale = 5,
        ColOffset = 6,
        ColTare = 8,
        ColAlarm = 9,
        ColLow = 10,
        ColHigh = 11
    };

    QTemporaryDir temp_;
    QString folder_, device_, sineName_;
    std::unique_ptr<UserStore> users_;
    std::unique_ptr<MainWindow> window_;
    double peak_ = 0.0;  // of the sine
    QStringList recordings_;

    QString file(const QString& name) const { return QDir(folder_).filePath(name); }
    void picture(const QString& name) { QVERIFY(window_->grab().save(file(name + QStringLiteral(".png")))); }

    QAction* action(const QString& text) const
    {
        for (auto* a : window_->findChildren<QAction*>())
            if (a->text().startsWith(text))
                return a;
        qWarning() << "no menu entry" << text;
        return nullptr;
    }
    static QPushButton* button(QWidget* parent, const QString& text)
    {
        for (auto* b : parent->findChildren<QPushButton*>())
            if (b->text().contains(text))
                return b;
        return nullptr;
    }
    QTabWidget* tabs() const
    {
        for (auto* t : window_->findChildren<QTabWidget*>())
            for (int i = 0; i < t->count(); ++i)
                if (qobject_cast<DashboardPage*>(t->widget(i)))
                    return t;
        return nullptr;
    }
    QDockWidget* dockOf(QWidget* widget) const
    {
        for (auto* dock : window_->findChildren<QDockWidget*>())
            if (dock->isAncestorOf(widget))
                return dock;
        return nullptr;
    }
    ChannelPtr channel(const QString& name) const
    {
        for (const auto& c : window_->registry().channels())
            if (c->name.contains(name))
                return c;
        return nullptr;
    }
    ChannelPtr sine() const { return channel(sineName_); }
    int row(const ChannelPtr& c) const
    {
        const auto& all = window_->registry().channels();
        return static_cast<int>(std::find(all.begin(), all.end(), c) - all.begin());
    }
    QTableWidget* table() const { return window_->findChild<ChannelTableWidget*>()->findChild<QTableWidget*>(); }
    static SampleBuffer::Stats last(const ChannelPtr& c, double seconds)
    {
        double t = 0, v = 0;
        c->buffer->latest(t, v);
        return c->buffer->stats(t - seconds, t);
    }
    bool oneSecondOf(const ChannelPtr& c) const { return static_cast<double>(last(c, 1.0).count) > sine()->sampleRate * 0.9; }

    // Runs when the next modal dialog is open, while exec() blocks the caller
    void onDialog(const std::function<void(QDialog*)>& handler, QWidget* except = nullptr, int tries = 200)
    {
        QTimer::singleShot(50, this,
                           [this, handler, except, tries]
                           {
                               auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                               if (dialog && dialog != except && dialog->isVisible())
                                   handler(dialog);
                               else if (tries > 0)
                                   onDialog(handler, except, tries - 1);
                           });
    }
    static void pressOk(QDialog* dialog) { dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->click(); }
    static void chooseFile(QDialog* dialog, const QString& path)
    {
        auto* files = qobject_cast<QFileDialog*>(dialog);
        QVERIFY(files);
        files->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"))->setText(path);
        QMetaObject::invokeMethod(files, "accept");
    }

    void openWindow()
    {
        window_ = std::make_unique<MainWindow>(QCoreApplication::applicationDirPath());
        window_->setUserStore(users_.get());
        window_->setCurrentUser(std::nullopt);
        window_->resize(1500, 950);
        window_->show();
        QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    }

private Q_SLOTS:
    void initTestCase()
    {
        device_ = qEnvironmentVariable("DAQ_STUDIO_TEST_DEVICE", QStringLiteral("daqref://device0"));
        sineName_ = qEnvironmentVariable("DAQ_STUDIO_TEST_CHANNEL", QStringLiteral("AI0"));
        folder_ = qEnvironmentVariable("DAQ_STUDIO_TEST_OUTPUT", temp_.path());
        QVERIFY(QDir().mkpath(folder_));
        users_ = std::make_unique<UserStore>(QDir(temp_.path()).filePath(QStringLiteral("users.json")));
        openWindow();
    }

    void cleanupTestCase()
    {
        window_.reset();
        Theme::instance().apply(false);
    }

    void connectAndAcquire()
    {
        window_->connectTo(device_);
        QVERIFY(window_->registry().channels().size() >= 2);
        QVERIFY2(sine(), "channel with the sine not found");
        action(QStringLiteral("開始擷取"))->trigger();
        QVERIFY(window_->engine().running());
        QTRY_VERIFY_WITH_TIMEOUT(oneSecondOf(sine()), 10000);
        peak_ = last(sine(), 1.0).max;
        QVERIFY(peak_ > 0.5);
        for (const auto& c : window_->registry().channels())
        {
            const auto s = last(c, 1.0);
            qInfo() << c->name << c->sampleRate << "S/s  min" << s.min << "max" << s.max << "rms" << s.rms;
            QVERIFY(s.count > 0);
        }
    }

    void channelTable()
    {
        const auto c = sine();
        const int r = row(c);
        const QString oldName = c->name;
        table()->item(r, ColName)->setText(QStringLiteral("Renamed"));
        QCOMPARE(c->name, QStringLiteral("Renamed"));
        table()->item(r, ColName)->setText(oldName);
        QCOMPARE(c->name, oldName);
        table()->item(r, ColUnit)->setText(QStringLiteral("Nm"));
        QCOMPARE(c->unit, QStringLiteral("Nm"));
        table()->item(r, ColScale)->setText(QStringLiteral("abc"));  // not a number: keeps the old value
        QCOMPARE(c->scaleA.load(), 1.0);

        // Scaling: 0 -> 5, peak -> 5 + 2 * peak
        table()->item(r, ColScale)->setText(QStringLiteral("2"));
        table()->item(r, ColOffset)->setText(QStringLiteral("5"));
        QTest::qWait(2500);
        auto s = last(c, 1.0);
        QVERIFY2(std::fabs(s.max - (5 + 2 * peak_)) < 0.05 * peak_, qPrintable(QString::number(s.max)));
        QVERIFY2(std::fabs(s.mean - 5) < 0.05 * peak_, qPrintable(QString::number(s.mean)));

        // Tare removes the offset
        auto* tare = qobject_cast<QPushButton*>(table()->cellWidget(r, ColTare));
        QVERIFY(tare);
        tare->click();
        QTest::qWait(2500);
        s = last(c, 1.0);
        QVERIFY2(std::fabs(s.mean) < 0.05 * peak_, qPrintable(QString::number(s.mean)));
        button(window_->findChild<ChannelTableWidget*>(), QStringLiteral("清除歸零"))->click();
        QCOMPARE(c->tare.load(), 0.0);
        table()->item(r, ColScale)->setText(QStringLiteral("1"));
        table()->item(r, ColOffset)->setText(QStringLiteral("0"));
        QTest::qWait(1500);
        QVERIFY(std::fabs(last(c, 1.0).max - peak_) < 0.05 * peak_);

        // Hide and show
        table()->item(r, 0)->setCheckState(Qt::Unchecked);
        QTRY_VERIFY(!c->enabled);
        table()->item(r, 0)->setCheckState(Qt::Checked);
        QTRY_VERIFY(c->enabled);
        QTRY_VERIFY(window_->engine().running());
        QTRY_VERIFY_WITH_TIMEOUT(oneSecondOf(sine()), 10000);
    }

    // Right-click a channel, "two-point calibration": with scaling and tare already set, the values must be right afterwards
    void calibration()
    {
        const auto c = sine();
        auto* widget = window_->findChild<ChannelTableWidget*>();
        c->scaleA = 2.0;
        c->scaleB = 5.0;
        c->tare = 3.0;  // the sine now goes from 2 - 2 * peak to 2 + 2 * peak; afterwards it must be 100 +- 10
        QTest::qWait(1500);
        const double before[2] = {2 - 2 * peak_, 2 + 2 * peak_}, after[2] = {90, 110};
        bool refused = false;
        double taken = 0;
        onDialog(
            [&](QDialog* d)
            {
                const auto spins = d->findChildren<QDoubleSpinBox*>();
                pressOk(d);  // twice the same value: not possible
                refused = d->isVisible();
                for (auto* b : d->findChildren<QPushButton*>())
                    if (b->text() == QStringLiteral("取目前值"))
                        b->click();
                qInfo() << "taken from the signal:" << spins[0]->value() << spins[1]->value();
                taken = spins[0]->value();
                for (int i = 0; i < 2; ++i)
                {
                    spins[i]->setValue(before[i]);
                    spins[i + 2]->setValue(after[i]);
                }
                d->grab().save(file(QStringLiteral("calibration.png")));
                pressOk(d);
            });
        QMenu menu;
        widget->fillMenu(menu, widget->mapFromGlobal(table()->viewport()->mapToGlobal(table()->visualItemRect(table()->item(row(c), ColName)).center())));
        QAction* found = nullptr;
        for (auto* a : menu.actions())
            if (a->text().contains(QStringLiteral("兩點校正")))
                found = a;
        QVERIFY(found);
        found->trigger();
        QVERIFY(refused);
        QVERIFY(std::fabs(taken - 2) < 0.1 * peak_);  // mean of the last half second
        QCOMPARE(c->tare.load(), 0.0);
        QTest::qWait(2500);
        const auto st = last(c, 1.0);
        qInfo() << "calibrated:" << st.min << st.max;
        QVERIFY(std::fabs(st.min - 90) < 0.5 && std::fabs(st.max - 110) < 0.5);
        c->scaleA = 1.0;
        c->scaleB = 0.0;
        window_->registry().notifySettingsChanged();
        QTest::qWait(1500);
    }

    void mathChannels()
    {
        const auto add = [&](const QString& name, double cutoff)
        {
            onDialog(
                [=](QDialog* d)
                {
                    d->findChildren<QLineEdit*>()[0]->setText(name);
                    auto* ok = d->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
                    const bool okWithoutInput = ok->isEnabled();
                    d->findChild<QListWidget*>()->item(row(sine()))->setCheckState(Qt::Checked);
                    bool okWithBadFormula = true;
                    for (auto* e : d->findChildren<QLineEdit*>())
                        if (e->placeholderText().contains(QStringLiteral("sin cos")))
                        {
                            e->setText(QStringLiteral("a * ("));
                            okWithBadFormula = ok->isEnabled();
                            e->setText(QStringLiteral("a * 2"));
                        }
                    auto* combo = d->findChild<QComboBox*>();
                    combo->setCurrentIndex(combo->findData(QStringLiteral("lowpass")));
                    d->findChild<QDoubleSpinBox*>()->setValue(cutoff);
                    d->grab().save(file(QStringLiteral("math_dialog.png")));
                    ok->click();
                    QVERIFY(!okWithoutInput);
                    QVERIFY(!okWithBadFormula);
                });
            action(QStringLiteral("新增數學通道"))->trigger();
        };
        add(QStringLiteral("Double"), 200);
        add(QStringLiteral("Slow"), 5);
        const auto twice = channel(QStringLiteral("Double")), slow = channel(QStringLiteral("Slow"));
        QVERIFY(twice && slow);
        QVERIFY(window_->engine().running());
        QTRY_VERIFY_WITH_TIMEOUT(oneSecondOf(slow), 10000);
        QTest::qWait(2000);
        qInfo() << "a*2, 200 Hz: max" << last(twice, 1.0).max << "  a*2, 5 Hz: max" << last(slow, 1.0).max;
        QVERIFY(std::fabs(last(twice, 1.0).max - 2 * peak_) < 0.1 * peak_);
        QVERIFY(last(slow, 1.0).max < 0.5 * peak_);  // a 10 Hz sine is far above the cutoff
    }

    void allPanels()
    {
        action(QStringLiteral("新增儀表板分頁"))->trigger();
        for (auto* menu : window_->findChildren<QMenu*>())
            if (menu->title() == QStringLiteral("新增顯示面板"))
            {
                QCOMPARE(menu->actions().size(), qsizetype(6));
                for (auto* entry : menu->actions())
                    entry->trigger();
            }
        auto* page = qobject_cast<DashboardPage*>(tabs()->currentWidget());
        QVERIFY(page);
        action(QStringLiteral("2 欄"))->trigger();
        QCOMPARE(page->columns(), 2);
        for (const char* type : {"gauge", "bar", "xy", "fft", "yt", "numeric"})
        {
            DashboardPanel* found = nullptr;
            for (auto* p : page->findChildren<DashboardPanel*>())
                if (p->typeId() == QLatin1String(type))
                    found = p;
            QVERIFY2(found, type);
            if (qstrcmp(type, "xy") == 0)
                found->setChannelIds({sine()->id, channel(QStringLiteral("Double"))->id});
            if (qstrcmp(type, "fft") == 0)
                found->setChannelIds({sine()->id});
        }
        auto* channelDock = dockOf(window_->findChild<ChannelTableWidget*>());
        channelDock->hide();
        QTest::qWait(3000);
        QString peaks;
        for (auto* l : page->findChild<FftPanel*>()->findChildren<QLabel*>())
            if (l->text().contains(QStringLiteral("峰值")))
                peaks = l->text();
        qInfo() << peaks;
        QVERIFY(!peaks.isEmpty());
        picture(QStringLiteral("panels"));
        channelDock->show();

        // Settings of the gauge: channels, then the range
        onDialog(
            [=](QDialog* d)
            {
                d->grab().save(file(QStringLiteral("gauge_dialog.png")));
                pressOk(d);
                onDialog([](QDialog* range) { pressOk(range); });
            });
        page->findChild<GaugePanel*>()->configure();
    }

    void alarms()
    {
        const auto c = sine();
        const int r = row(c);
        table()->item(r, ColLow)->setText(QString::number(-peak_ / 2));
        table()->item(r, ColHigh)->setText(QString::number(peak_ / 2));
        table()->item(r, ColAlarm)->setCheckState(Qt::Checked);
        auto* panel = window_->findChild<AlarmPanel*>();
        dockOf(panel)->raise();
        auto* events = panel->findChild<QTableView*>()->model();
        bool shown = false;
        qint64 worst = 0;
        QElapsedTimer total, step;
        total.start();
        // Data that arrives late: time on the clock minus time of the newest sample
        double newest = 0, value = 0, least = 1e9, most = -1e9;
        QString late;
        while (total.elapsed() < 30000)
        {
            c->buffer->latest(newest, value);
            const double delay = static_cast<double>(total.elapsed()) / 1000.0 - newest;
            least = std::min(least, delay);
            if (delay > most + 0.1)
                late += QStringLiteral(" %1s:+%2").arg(total.elapsed() / 1000.0, 0, 'f', 1).arg(delay - least, 0, 'f', 2);
            most = std::max(most, delay);
            step.start();
            QTest::qWait(10);
            worst = std::max(worst, step.elapsed());
            for (auto* l : window_->statusBar()->findChildren<QLabel*>())
                shown = shown || l->text().contains(QStringLiteral("警報"));
        }
        qInfo() << "alarm events in 30 s:" << events->rowCount() << "longest pause of the window:" << worst << "ms";
        qInfo().noquote() << "data delay varied by" << most - least << "s" << late;
        picture(QStringLiteral("alarms"));

        // Delay: the sine is never outside this long, so there is no new alarm
        const auto boxes = panel->findChildren<QDoubleSpinBox*>();
        boxes[1]->setValue(5.0);
        QTest::qWait(1500);
        button(panel, QStringLiteral("清除"))->click();
        QTest::qWait(2000);
        QCOMPARE(events->rowCount(), 0);
        // The largest hysteresis: alarms still come and go
        boxes[1]->setValue(0.0);
        boxes[0]->setValue(50.0);
        QTest::qWait(2000);
        qInfo() << "events in 2 s with 50 % hysteresis:" << events->rowCount();
        QVERIFY(events->rowCount() > 8);
        boxes[0]->setValue(0.0);
        QVERIFY(shown);
        QStringList states;
        for (int i = 0; i < events->rowCount(); ++i)
            states << events->index(i, 3).data().toString();
        QVERIFY(states.contains(QStringLiteral("超過上限")));
        QVERIFY(states.contains(QStringLiteral("低於下限")));
        QVERIFY(states.contains(QStringLiteral("已恢復正常")));

        const QString csv = file(QStringLiteral("alarms.csv"));
        QFile::remove(csv);
        onDialog([=](QDialog* d) { chooseFile(d, csv); });
        button(panel, QStringLiteral("匯出"))->click();
        QVERIFY(QFileInfo(csv).size() > 100);

        // Off: the alarm must not stay on. Switched off while the limit is exceeded, so try it a few times.
        for (int i = 0; i < 6; ++i)
        {
            table()->item(r, ColAlarm)->setCheckState(Qt::Checked);
            QTest::qWait(330 + 17 * i);
            table()->item(r, ColAlarm)->setCheckState(Qt::Unchecked);
            QTest::qWait(700);
            for (auto* l : panel->findChildren<QLabel*>())
                QVERIFY2(!l->text().contains(QStringLiteral("目前超限")), "the panel shows an alarm after the check was switched off");
            for (auto* l : window_->statusBar()->findChildren<QLabel*>())
                QVERIFY2(!l->text().contains(QStringLiteral("警報")), "the status bar shows an alarm after the check was switched off");
        }
        QVERIFY2(worst < 500, "the window is blocked while alarms come in");
    }

    void record()
    {
        table()->item(row(sine()), ColAlarm)->setCheckState(Qt::Unchecked);
        auto* panel = window_->findChild<RecordingPanel*>();
        panel->findChildren<QLineEdit*>()[0]->setText(folder_);
        panel->findChildren<QLineEdit*>()[1]->setText(QStringLiteral("manual"));
        for (auto* box : panel->findChildren<QCheckBox*>())
            if (!box->text().contains(QStringLiteral("觸發")))
                box->setChecked(box->isEnabled());
        const auto before = QDir(folder_).entryList(QDir::Files);
        button(panel, QStringLiteral("開始錄製"))->click();
        QTest::qWait(5000);
        dockOf(panel)->raise();
        picture(QStringLiteral("recording"));
        button(panel, QStringLiteral("停止錄製"))->click();
        QTest::qWait(500);
        for (const auto& name : QDir(folder_).entryList({QStringLiteral("manual*")}, QDir::Files))
            if (!before.contains(name) && !name.endsWith(QLatin1String("_info.json")))
                recordings_ << file(name);
        qInfo() << recordings_;
        QCOMPARE(recordings_.size(), qsizetype(hdf5Supported() ? 3 : 2));
        for (const auto& path : recordings_)
        {
            std::vector<LoadedChannel> loaded;
            QCOMPARE(readRecording(path, loaded), QString());
            QCOMPARE(loaded.size(), window_->registry().enabledChannels().size());
            for (const auto& c : loaded)
            {
                QVERIFY(c.t.size() > 1);
                QVERIFY2(std::fabs(c.t.back() - c.t.front() - 5.0) < 1.0, qPrintable(c.name));
            }
        }
    }

    void playback()
    {
        QVERIFY(!recordings_.isEmpty());
        for (const auto& path : recordings_)
        {
            onDialog([=](QDialog* d) { chooseFile(d, path); });
            action(QStringLiteral("開啟錄製檔"))->trigger();
            auto* page = qobject_cast<PlaybackPage*>(tabs()->currentWidget());
            QVERIFY(page);
            QCOMPARE(QFileInfo(page->path()), QFileInfo(path));
            auto* plot = page->plot();
            QTest::qWait(200);
            QTest::mouseClick(plot, Qt::LeftButton, Qt::NoModifier, QPoint(plot->width() / 3, plot->height() / 2));
            QTest::mouseClick(plot, Qt::LeftButton, Qt::ShiftModifier, QPoint(plot->width() * 2 / 3, plot->height() / 2));
            QVERIFY(plot->hasCursorA() && plot->hasCursorB());
            const double from = plot->cursorA(), to = plot->cursorB();
            QVERIFY(to - from > 0.5);
            bool found = false;
            for (const auto& r : page->rows())
                if (r.name.contains(sineName_))
                {
                    found = true;
                    qInfo() << QFileInfo(path).suffix() << from << to << "max" << r.max << "rms" << r.rms << "n" << r.count;
                    QVERIFY(std::fabs(r.max - peak_) < 0.05 * peak_);
                    QVERIFY(std::fabs(r.rms - peak_ / std::sqrt(2.0)) < 0.1 * peak_);
                }
            QVERIFY(found);
            picture(QStringLiteral("playback_") + QFileInfo(path).suffix());

            const QString target = file(QStringLiteral("segment_%1.csv").arg(QFileInfo(path).suffix()));
            QFile::remove(target);
            onDialog([=](QDialog* d) { chooseFile(d, target); });
            button(page, QStringLiteral("匯出區段"))->click();
            std::vector<LoadedChannel> segment;
            QCOMPARE(readRecording(target, segment), QString());
            QVERIFY(std::fabs(segment[0].t.back() - segment[0].t.front() - (to - from)) < 0.01);
        }
    }

    void triggeredRecording()
    {
        auto* panel = window_->findChild<RecordingPanel*>();
        panel->findChildren<QLineEdit*>()[1]->setText(QStringLiteral("trigger"));
        QCheckBox* triggered = nullptr;
        for (auto* box : panel->findChildren<QCheckBox*>())
        {
            if (box->text().contains(QStringLiteral("觸發")))
                triggered = box;
            else
                box->setChecked(box->text() == QStringLiteral("CSV"));
        }
        QVERIFY(triggered);
        triggered->setChecked(true);
        auto* source = panel->findChildren<QComboBox*>()[0];
        source->setCurrentIndex(source->findData(sine()->id));
        QVERIFY(source->currentIndex() >= 0);
        const auto spins = panel->findChildren<QDoubleSpinBox*>();  // duration, level, before, after
        QVERIFY(spins.size() >= 4);
        spins[1]->setValue(peak_ / 2);
        spins[2]->setValue(0.5);
        spins[3]->setValue(1.0);
        const auto before = QDir(folder_).entryList(QDir::Files);
        // Keep the signal below the level until enough data before the trigger was collected
        sine()->scaleB = -3 * peak_;
        QTest::qWait(1500);
        button(panel, QStringLiteral("等待觸發"))->click();
        QVERIFY(button(panel, QStringLiteral("停止錄製")));
        QTest::qWait(1500);
        QVERIFY(button(panel, QStringLiteral("停止錄製")));  // still waiting
        sine()->scaleB = 0.0;
        QTRY_VERIFY_WITH_TIMEOUT(button(panel, QStringLiteral("等待觸發")) != nullptr, 10000);  // finishes by itself
        QTest::qWait(300);
        QString path;
        for (const auto& name : QDir(folder_).entryList({QStringLiteral("trigger*.csv")}, QDir::Files))
            if (!before.contains(name))
                path = file(name);
        QVERIFY(!path.isEmpty());
        triggered->setChecked(false);
        std::vector<LoadedChannel> loaded;
        QCOMPARE(readRecording(path, loaded), QString());
        for (const auto& c : loaded)
            if (c.name.contains(sineName_))
            {
                // The value passes the level at the trigger: search it near the expected time
                const double start = c.t.front();
                double crossing = -1;
                for (size_t i = 1; i < c.t.size(); ++i)
                    if (c.v[i - 1] < peak_ / 2 && c.v[i] >= peak_ / 2 && std::fabs(c.t[i] - start - 0.5) < std::fabs(crossing - 0.5))
                        crossing = c.t[i] - start;
                qInfo() << "triggered: length" << c.t.back() - start << "crossing at" << crossing;
                QVERIFY(std::fabs(c.t.back() - start - 1.5) < 0.05);
                QVERIFY(std::fabs(crossing - 0.5) < 0.005);
            }
    }

    // Files that are split by time or size must fit together: no sample lost, doubled or marked as missing at the cut
    void splitRecording()
    {
        auto* panel = window_->findChild<RecordingPanel*>();
        const auto spins = panel->findChildren<QDoubleSpinBox*>();  // ..., split time, split size, free space
        QVERIFY(spins.size() >= 7);
        for (const bool bySize : {false, true})
        {
            const QString base = bySize ? QStringLiteral("splitsize") : QStringLiteral("splittime");
            panel->findChildren<QLineEdit*>()[1]->setText(base);
            spins[4]->setValue(bySize ? 0 : 1);
            spins[5]->setValue(bySize ? 1 : 0);
            const auto before = QDir(folder_).entryList(QDir::Files);
            quint64 gaps = 0, gapsAfter = 0;
            for (const auto& c : window_->registry().channels())
                gaps += c->gapCount;
            button(panel, QStringLiteral("開始錄製"))->click();
            QTest::qWait(4500);
            button(panel, QStringLiteral("停止錄製"))->click();
            QTest::qWait(500);
            for (const auto& c : window_->registry().channels())
                gapsAfter += c->gapCount;
            QStringList parts;
            for (const auto& name : QDir(folder_).entryList({base + QStringLiteral("*.csv")}, QDir::Files, QDir::Name))
                if (!before.contains(name))
                    parts << name;
            qInfo() << parts.size() << "parts";
            if (!bySize)
                QVERIFY(parts.size() >= 4);
            double previous = 0.0;
            int emptyFields = 0;
            for (int i = 0; i < parts.size(); ++i)
            {
                std::vector<LoadedChannel> loaded;
                QCOMPARE(readRecording(file(parts[i]), loaded), QString());
                const double step = 1.0 / sine()->sampleRate;
                for (const auto& c : loaded)
                    if (c.name.contains(sineName_))
                    {
                        if (i > 0)
                        {
                            const double distance = (c.t.front() - previous) / step;
                            qInfo() << parts[i] << "starts" << distance << "samples after the previous part";
                            if (gaps == gapsAfter)
                                QVERIFY(std::fabs(distance - 1.0) < 0.1);
                        }
                        previous = c.t.back();
                    }
                if (i == 0)
                    continue;  // channels do not start at exactly the same time
                QFile csv(file(parts[i]));
                QVERIFY(csv.open(QIODevice::ReadOnly));
                for (const auto& line : csv.readAll().split('\n'))
                    if (line.contains(",,") || line.trimmed().endsWith(','))
                        ++emptyFields;
            }
            qInfo() << "rows with empty values:" << emptyFields << "gaps while recording:" << gapsAfter - gaps;
            if (gaps == gapsAfter)
                QCOMPARE(emptyFields, 0);
        }
        spins[5]->setValue(0);
    }

    void sequence()
    {
        auto* panel = window_->findChild<SequencePanel*>();
        dockOf(panel)->raise();
        const auto add = [&](int type, double seconds, double min, double max)
        {
            onDialog(
                [=](QDialog* d)
                {
                    const auto combos = d->findChildren<QComboBox*>();
                    combos[0]->setCurrentIndex(type);
                    combos[1]->setCurrentIndex(combos[1]->findData(sine()->id));
                    const auto spins = d->findChildren<QDoubleSpinBox*>();
                    spins[0]->setValue(seconds);
                    spins[1]->setValue(min);
                    spins[2]->setValue(max);
                    pressOk(d);
                });
            button(panel, QStringLiteral("新增步驟"))->click();
        };
        add(0, 0.5, 0, 0);
        add(1, 1.0, -1.1 * peak_, 1.1 * peak_);
        add(2, 1.0, -0.1 * peak_, 0.1 * peak_);
        add(3, 1.0, 0, 0);
        QCOMPARE(panel->steps().size(), size_t(4));

        const QString path = file(QStringLiteral("test.daqseq"));
        QFile::remove(path);
        onDialog([=](QDialog* d) { chooseFile(d, path); });
        button(panel, QStringLiteral("儲存"))->click();
        panel->setSteps({});
        onDialog([=](QDialog* d) { chooseFile(d, path); });
        button(panel, QStringLiteral("載入"))->click();
        QCOMPARE(panel->steps().size(), size_t(4));

        QSignalSpy finished(&panel->runner(), &SequenceRunner::finished);
        button(panel, QStringLiteral("執行"))->click();
        QVERIFY(finished.wait(15000));
        qInfo().noquote() << panel->resultLines().join(QStringLiteral("\n"));
        QVERIFY(panel->runner().allPassed());

        // A limit that is exceeded must fail
        add(1, 0.5, -0.5 * peak_, 0.5 * peak_);
        button(panel, QStringLiteral("執行"))->click();
        QVERIFY(finished.wait(15000));
        QVERIFY(!panel->runner().allPassed());
        QCOMPARE(panel->runner().results().size(), size_t(5));
        QVERIFY(!panel->runner().results().back().passed);
        QTest::qWait(200);
        picture(QStringLiteral("sequence"));
    }

    void reports()
    {
        auto* all = tabs();
        int live = -1, playback = -1;
        for (int i = 0; i < all->count(); ++i)
            (qobject_cast<PlaybackPage*>(all->widget(i)) ? playback : live) = i;
        QVERIFY(live >= 0 && playback >= 0);
        for (const int index : {live, playback})
        {
            all->setCurrentIndex(index);
            QTest::qWait(300);
            const QString path = file(index == live ? QStringLiteral("report_live.pdf") : QStringLiteral("report_playback.pdf"));
            QFile::remove(path);
            onDialog(
                [=](QDialog* d)
                {
                    d->findChildren<QLineEdit*>()[0]->setText(QStringLiteral("功能檢查報表"));
                    d->findChild<QPlainTextEdit*>()->setPlainText(QStringLiteral("備註：自動檢查"));
                    onDialog([=](QDialog* f) { chooseFile(f, path); }, d);
                    pressOk(d);
                });
            action(QStringLiteral("產生 PDF 報表"))->trigger();
            QVERIFY(QFileInfo(path).size() > 5000);
        }
    }

    void users()
    {
        // Test accounts with a random password, only in the temporary user list
        const QStringList names{QStringLiteral("test-admin"), QStringLiteral("test-operator"), QStringLiteral("test-engineer")};
        const QList<int> roles{2, 0, 1};
        const QString password = QUuid::createUuid().toString();
        onDialog(
            [=](QDialog* manager)
            {
                for (int i = 0; i < 3; ++i)
                {
                    onDialog(
                        [=](QDialog* d)
                        {
                            const auto edits = d->findChildren<QLineEdit*>();
                            edits[0]->setText(names[i]);
                            edits[1]->setText(password);
                            d->findChild<QComboBox*>()->setCurrentIndex(roles[i]);
                            pressOk(d);
                        },
                        manager);
                    button(manager, QStringLiteral("新增"))->click();
                }
                manager->grab().save(file(QStringLiteral("users.png")));
                manager->accept();
            });
        action(QStringLiteral("使用者管理"))->trigger();
        QCOMPARE(users_->users().size(), size_t(3));

        bool stayedOpen = false;
        const auto login = [&](const QString& name, const QString& secret)
        {
            onDialog(
                [=, &stayedOpen](QDialog* d)
                {
                    const auto edits = d->findChildren<QLineEdit*>();
                    edits[0]->setText(name);
                    edits[1]->setText(secret);
                    pressOk(d);
                    stayedOpen = d->isVisible();
                    if (stayedOpen)
                        d->reject();
                });
            action(QStringLiteral("切換使用者"))->trigger();
        };
        struct Expected
        {
            QString name;
            bool engineer, manage;
        };
        for (const auto& e : {Expected{names[0], true, true}, Expected{names[2], true, false}, Expected{names[1], false, false}})
        {
            login(e.name, password);
            QVERIFY(!stayedOpen);
            qInfo() << e.name;
            QTest::qWait(1200);  // must stay like this while data comes in
            for (const auto& text : {QStringLiteral("新增裝置"), QStringLiteral("加入模擬裝置"), QStringLiteral("移除選取的裝置"), QStringLiteral("移除全部裝置"),
                                     QStringLiteral("新增數學通道"), QStringLiteral("開啟專案")})
                QVERIFY2(action(text)->isEnabled() == e.engineer, qPrintable(text));
            QCOMPARE(action(QStringLiteral("使用者管理"))->isEnabled(), e.manage);
            QCOMPARE(window_->findChild<ChannelTableWidget*>()->isEnabled(), e.engineer);
            QVERIFY(window_->findChild<RecordingPanel*>()->isEnabled());
            QVERIFY(window_->findChild<SequencePanel*>()->isEnabled());
        }
        picture(QStringLiteral("operator"));
        auto* widget = window_->findChild<ChannelTableWidget*>();
        QMenu menu;
        widget->fillMenu(menu, widget->mapFromGlobal(table()->viewport()->mapToGlobal(table()->visualItemRect(table()->item(0, ColName)).center())));
        QVERIFY2(menu.isEmpty(), "the operator can change channels in the menu");
        login(names[0], QStringLiteral("wrong"));
        QVERIFY(stayedOpen);
        QVERIFY(!window_->allowed(Permission::ManageUsers));  // still the operator
    }

    void removeUsers()
    {
        for (const auto& u : users_->users())
            if (u.role != Role::Admin)
                QCOMPARE(users_->removeUser(u.name), QString());
        QCOMPARE(users_->users().size(), size_t(1));
        QVERIFY(!users_->removeUser(users_->users().front().name).isEmpty());  // the last administrator stays

        // Switch the login off: asks first, then everything is allowed again
        window_->setCurrentUser(users_->users().front());
        for (const auto answer : {QMessageBox::No, QMessageBox::Yes})
        {
            onDialog(
                [=](QDialog* manager)
                {
                    onDialog([=](QDialog* d) { qobject_cast<QMessageBox*>(d)->button(answer)->click(); }, manager);
                    button(manager, QStringLiteral("停用登入"))->click();
                    if (manager->isVisible())
                        manager->accept();
                });
            action(QStringLiteral("使用者管理"))->trigger();
            QCOMPARE(users_->users().size(), answer == QMessageBox::Yes ? size_t(0) : size_t(1));
        }
        QVERIFY(action(QStringLiteral("新增裝置"))->isEnabled());
        users_ = std::make_unique<UserStore>(QDir(temp_.path()).filePath(QStringLiteral("no_users.json")));
        window_->setUserStore(users_.get());
        window_->setCurrentUser(std::nullopt);
        QVERIFY(action(QStringLiteral("新增裝置"))->isEnabled());
    }

    // Help menu: the manual in the language of the window, else the other one, else a message
    void manuals()
    {
        OpenedFiles opened;
        QDesktopServices::setUrlHandler(QStringLiteral("file"), &opened, "open");
        const QDir program(QCoreApplication::applicationDirPath());
        const QDir folder(program.filePath(QStringLiteral("manual")));
        const auto name = [](const char* rest) { return QStringLiteral("openDAQ_Studio_Manual_") + QLatin1String(rest); };
        QStringList created;
        const bool own = !folder.exists();
        if (own)
        {
            bool told = false;
            onDialog(
                [&](QDialog* d)
                {
                    told = true;
                    d->accept();
                });
            action(QStringLiteral("使用手冊（PDF"))->trigger();
            QVERIFY(told);
            program.mkpath(QStringLiteral("manual"));
        }
        for (const char* rest : {"zh-TW.html", "zh-TW.pdf", "en.html"})
            if (!folder.exists(name(rest)))
            {
                QFile f(folder.filePath(name(rest)));
                QVERIFY(f.open(QIODevice::WriteOnly));
                created << name(rest);
            }
        action(QStringLiteral("使用手冊（含影片"))->trigger();
        action(QStringLiteral("使用手冊（PDF"))->trigger();
        QTranslator translator;
        QVERIFY(translator.load(QStringLiteral("daq_studio_en"), program.filePath(QStringLiteral("translations"))));
        QCoreApplication::installTranslator(&translator);
        action(QStringLiteral("使用手冊（含影片"))->trigger();
        action(QStringLiteral("使用手冊（PDF"))->trigger();
        QCoreApplication::removeTranslator(&translator);
        QDesktopServices::unsetUrlHandler(QStringLiteral("file"));
        const bool englishPdf = folder.exists(name("en.pdf"));
        for (const auto& f : created)
            QFile::remove(folder.filePath(f));
        if (own)
            program.rmdir(QStringLiteral("manual"));
        QCOMPARE(opened.files, (QStringList{name("zh-TW.html"), name("zh-TW.pdf"), name("en.html"), name(englishPdf ? "en.pdf" : "zh-TW.pdf")}));
    }

    void help()
    {
        auto* learn = window_->learnController();
        auto* all = tabs();
        QWidget* playback = nullptr;
        QStringList missing;
        const auto check = [&](const QString& part, QWidget* w)
        {
            const auto topic = learn->requestAt(w, w->mapToGlobal(w->rect().center())).topic;
            qInfo().noquote() << part << "->" << topic;
            if (topic.isEmpty())
                missing << part;
        };
        for (int i = 0; i < all->count(); ++i)
        {
            all->setCurrentIndex(i);
            QTest::qWait(100);
            if (auto* page = qobject_cast<PlaybackPage*>(all->widget(i)))
            {
                if (!playback)
                    check(QStringLiteral("playback"), playback = page->plot());
            }
            else
                for (auto* p : all->widget(i)->findChildren<DashboardPanel*>())
                    check(p->typeId(), p);
        }
        for (QWidget* w : std::initializer_list<QWidget*>{window_->findChild<ChannelTableWidget*>(), window_->findChild<PropertyPanel*>(),
                                                          window_->findChild<RecordingPanel*>(), window_->findChild<AlarmPanel*>(),
                                                          window_->findChild<SequencePanel*>()})
        {
            dockOf(w)->show();
            dockOf(w)->raise();
            QTest::qWait(50);
            check(QString::fromLatin1(w->metaObject()->className()), w);
        }
        for (auto* menu : window_->findChildren<QMenu*>())
            if (menu->title() == QStringLiteral("說明主題"))
                for (auto* entry : menu->actions())
                {
                    entry->trigger();
                    QVERIFY(!window_->learnPanel()->currentTopic().isEmpty());
                }
        QVERIFY2(missing.isEmpty(), qPrintable(QStringLiteral("no help topic: ") + missing.join(QStringLiteral(", "))));
    }

    void displayOptions()
    {
        auto& options = AppOptions::instance();
        for (const bool on : {true, false})
        {
            onDialog(
                [=](QDialog* d)
                {
                    for (auto* box : d->findChildren<QCheckBox*>())
                        if (box->text().contains(QStringLiteral("每一個取樣點")) == on)
                            box->setChecked(true);
                        else
                            box->setChecked(false);
                    d->grab().save(file(QStringLiteral("options.png")));
                    pressOk(d);
                });
            action(QStringLiteral("顯示選項"))->trigger();
            QCOMPARE(options.allPoints(), on);
            QCOMPARE(options.showGaps(), !on);
            QCOMPARE(options.gapStatistics(), !on);
            tabs()->setCurrentIndex(0);
            qint64 worst = 0;
            QElapsedTimer total, step;
            total.start();
            while (total.elapsed() < 3000)
            {
                step.start();
                QTest::qWait(10);
                worst = std::max(worst, step.elapsed());
            }
            qInfo() << "every sample:" << on << "longest pause of the window:" << worst << "ms";
            QVERIFY2(worst < 1000, "the window is blocked");
            picture(on ? QStringLiteral("every_sample") : QStringLiteral("min_max"));
        }
    }

    void english()
    {
        QTranslator translator;
        QVERIFY2(translator.load(QStringLiteral("daq_studio_en"), QCoreApplication::applicationDirPath() + QStringLiteral("/translations")),
                 "daq_studio_en.qm missing");
        QCoreApplication::installTranslator(&translator);
        {
            MainWindow window(QCoreApplication::applicationDirPath());
            window.resize(1500, 950);
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            QTest::qWait(300);
            window.grab().save(file(QStringLiteral("english.png")));
            QStringList chinese;
            const auto check = [&](const QString& text)
            {
                for (const QChar c : text)
                    if (c.unicode() >= 0x4e00 && c.unicode() <= 0x9fff)
                    {
                        chinese << text;
                        return;
                    }
            };
            for (auto* a : window.menuBar()->actions())
                check(a->text());
            for (auto* m : window.menuBar()->findChildren<QMenu*>())
                for (auto* a : m->actions())
                    check(a->text());
            for (auto* d : window.findChildren<QDockWidget*>())
                check(d->windowTitle());
            chinese.removeDuplicates();
            qInfo().noquote() << "not translated:" << chinese.join(QStringLiteral(" | "));
        }
        QCoreApplication::removeTranslator(&translator);
    }

    void projectFile()
    {
        const auto c = sine();
        const QString path = file(QStringLiteral("check.daqproj"));
        QFile::remove(path);
        table()->item(row(c), ColUnit)->setText(QStringLiteral("kN"));
        table()->item(row(c), ColScale)->setText(QStringLiteral("3"));
        onDialog([=](QDialog* d) { chooseFile(d, path); });
        action(QStringLiteral("儲存專案"))->trigger();
        QVERIFY(QFileInfo(path).size() > 100);
        const auto panelCount = [&]
        {
            int n = 0;
            for (auto* p : window_->findChildren<DashboardPage*>())
                n += static_cast<int>(p->findChildren<DashboardPanel*>().size());
            return n;
        };
        const int panels = panelCount();

        // New window: theme and layout come from the settings, the rest from the project
        action(QStringLiteral("深色主題"))->trigger();
        QVERIFY(Theme::instance().dark());
        dockOf(window_->findChild<SequencePanel*>())->close();
        window_->close();
        window_.reset();
        QVERIFY(QSettings().value(QStringLiteral("darkTheme")).toBool());
        openWindow();
        QVERIFY2(dockOf(window_->findChild<SequencePanel*>())->isHidden(), "layout not restored");
        QVERIFY(action(QStringLiteral("深色主題"))->isChecked());

        onDialog([=](QDialog* d) { chooseFile(d, path); });
        action(QStringLiteral("開啟專案"))->trigger();
        QVERIFY(sine());
        QCOMPARE(sine()->unit, QStringLiteral("kN"));
        QCOMPARE(sine()->scaleA.load(), 3.0);
        QVERIFY(channel(QStringLiteral("Double")) && channel(QStringLiteral("Slow")));
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);  // panels that were replaced
        QCOMPARE(panelCount(), panels);
        window_->startAcquisition();
        const auto twice = channel(QStringLiteral("Double"));
        QTRY_VERIFY_WITH_TIMEOUT(oneSecondOf(twice), 15000);
        QTest::qWait(1500);
        QVERIFY(std::fabs(last(twice, 1.0).max - 6 * peak_) < 0.6 * peak_);
        tabs()->setCurrentIndex(1);
        QTest::qWait(2000);
        picture(QStringLiteral("project_dark"));
    }
};

int main(int argc, char* argv[])
{
    QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);  // so that the file dialogs can be operated
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("openDAQ Studio Feature Check"));
    QApplication::setOrganizationName(QStringLiteral("openDAQ Studio Tests"));
    QTemporaryDir settingsFolder;
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, settingsFolder.path());
    Theme::instance().apply(false);
    FeatureCheck check;
    return QTest::qExec(&check, argc, argv);
}

#include "feature_check.moc"
