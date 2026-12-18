// Test for the automated test sequence: synthetic channel data, short steps, real event loop.
#include <QGuiApplication>
#include <QEventLoop>
#include <QJsonDocument>
#include <QTimer>

#include <cstdio>

#include "core/channel_registry.h"
#include "core/report_writer.h"
#include "core/test_sequence.h"
#include "core/user_store.h"
#include <QFile>
#include <QTemporaryDir>

using namespace daq_studio;

static int failures = 0;
#define CHECK(cond)                                                       \
    do                                                                    \
    {                                                                     \
        if (!(cond))                                                      \
        {                                                                 \
            std::printf("FAIL line %d: %s\n", __LINE__, #cond);           \
            ++failures;                                                   \
        }                                                                 \
    } while (0)

int main(int argc, char** argv)
{
    QGuiApplication app(argc, argv);
    ChannelRegistry registry;
    auto ch = registry.addMathChannel(QStringLiteral("T"));
    double t[100], v[100];
    for (int i = 0; i < 100; ++i)
    {
        t[i] = i * 0.01;
        v[i] = 5.0 + (i % 2 ? 0.1 : -0.1);
    }
    ch->buffer->append(t, v, 100);

    std::vector<SequenceStep> steps;
    SequenceStep wait;
    wait.type = SequenceStep::Type::Wait;
    wait.seconds = 0.1;
    steps.push_back(wait);
    SequenceStep range;
    range.type = SequenceStep::Type::CheckRange;
    range.channelId = ch->id;
    range.min = 4.0;
    range.max = 6.0;
    range.seconds = 0.5;
    steps.push_back(range);
    SequenceStep mean;
    mean.type = SequenceStep::Type::CheckMean;
    mean.channelId = ch->id;
    mean.min = 0.0;
    mean.max = 1.0;  // fails: mean is 5
    mean.seconds = 0.5;
    steps.push_back(mean);
    SequenceStep rec;
    rec.type = SequenceStep::Type::Record;
    rec.seconds = 0.1;
    steps.push_back(rec);

    // JSON round trip
    const auto back = SequenceStep::fromJson(range.toJson());
    CHECK(back.type == range.type && back.channelId == range.channelId && back.max == 6.0 && back.seconds == 0.5);

    int started = 0, stopped = 0;
    SequenceRunner runner(registry);
    runner.setRecordHooks([&]() { ++started; return QString(); }, [&]() { ++stopped; });
    QEventLoop loop;
    bool finishedPassed = true;
    int finishedSteps = 0;
    QObject::connect(&runner, &SequenceRunner::stepFinished, [&](int, const StepResult&) { ++finishedSteps; });
    QObject::connect(&runner, &SequenceRunner::finished, [&](bool ok) { finishedPassed = ok; loop.quit(); });
    runner.start(steps);
    QTimer::singleShot(10000, &loop, &QEventLoop::quit);
    loop.exec();

    CHECK(!runner.running());
    CHECK(finishedSteps == 4);
    CHECK(runner.results().size() == 4);
    CHECK(!finishedPassed);
    CHECK(!runner.allPassed());
    if (runner.results().size() == 4)
    {
        CHECK(runner.results()[0].passed);
        CHECK(runner.results()[1].passed);
        CHECK(!runner.results()[2].passed);
        CHECK(runner.results()[3].passed);
    }
    CHECK(started == 1 && stopped == 1);

    // --- PDF report
    {
        QTemporaryDir dir;
        ReportData d;
        d.title = QStringLiteral("Test report");
        d.operatorName = QStringLiteral("tester");
        d.notes = QStringLiteral("notes");
        QImage img(400, 200, QImage::Format_RGB32);
        img.fill(Qt::white);
        d.plot = img;
        d.statHeader = {QStringLiteral("ch"), QStringLiteral("min"), QStringLiteral("max")};
        for (int i = 0; i < 80; ++i)  // enough rows for a second page
            d.statRows.push_back({QStringLiteral("CH%1").arg(i), QStringLiteral("0"), QStringLiteral("1")});
        d.alarmLines << QStringLiteral("12:00:00 CH1 high");
        d.hasSequence = true;
        d.sequencePassed = false;
        d.sequenceLines << QStringLiteral("FAIL step");
        const QString path = dir.filePath(QStringLiteral("r.pdf"));
        CHECK(writeReportPdf(path, d).isEmpty());
        QFile f(path);
        CHECK(f.open(QIODevice::ReadOnly));
        const QByteArray bytes = f.readAll();
        CHECK(bytes.startsWith("%PDF"));
        CHECK(bytes.size() > 2000);
        CHECK(!writeReportPdf(dir.filePath(QStringLiteral("nodir/x.pdf")), d).isEmpty());
    }

    // --- users and permissions
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("users.json"));
        UserStore store(path);
        CHECK(!store.hasUsers());
        CHECK(!store.addUser(QStringLiteral("op"), QStringLiteral("secret1"), Role::Operator).isEmpty());  // first must be admin
        CHECK(store.addUser(QStringLiteral("root"), QStringLiteral("pass1234"), Role::Admin).isEmpty());
        CHECK(store.addUser(QStringLiteral("op"), QStringLiteral("secret1"), Role::Operator).isEmpty());
        CHECK(!store.addUser(QStringLiteral("OP"), QStringLiteral("secret1"), Role::Operator).isEmpty());  // duplicate
        CHECK(!store.addUser(QStringLiteral("x"), QStringLiteral("123"), Role::Operator).isEmpty());       // too short
        CHECK(store.authenticate(QStringLiteral("op"), QStringLiteral("secret1")).has_value());
        CHECK(!store.authenticate(QStringLiteral("op"), QStringLiteral("wrong")).has_value());
        CHECK(!store.authenticate(QStringLiteral("nobody"), QStringLiteral("secret1")).has_value());
        CHECK(!store.removeUser(QStringLiteral("root")).isEmpty());  // last admin
        CHECK(store.setRole(QStringLiteral("op"), Role::Engineer).isEmpty());
        CHECK(store.setPassword(QStringLiteral("op"), QStringLiteral("newpass")).isEmpty());
        CHECK(!store.authenticate(QStringLiteral("op"), QStringLiteral("secret1")).has_value());
        UserStore again(path);  // reload from disk
        const auto u = again.authenticate(QStringLiteral("op"), QStringLiteral("newpass"));
        CHECK(u && u->role == Role::Engineer);
        QFile f(path);
        CHECK(f.open(QIODevice::ReadOnly));
        CHECK(!f.readAll().contains("newpass"));  // no clear text password
        CHECK(roleAllows(Role::Operator, Permission::Record) && !roleAllows(Role::Operator, Permission::ManageDevices));
        CHECK(roleAllows(Role::Engineer, Permission::EditMath) && !roleAllows(Role::Engineer, Permission::ManageUsers));
        CHECK(roleAllows(Role::Admin, Permission::ManageUsers));
    }

    std::printf(failures == 0 ? "SEQUENCE TEST PASSED\n" : "SEQUENCE TEST FAILED\n");
    return failures == 0 ? 0 : 1;
}
