// Self-contained test for the recorder (CSV / TDMS, manual and triggered). No openDAQ device needed.
#include <QCoreApplication>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QFile>
#include <QTemporaryDir>
#include <QTextStream>

#include <cmath>
#include <cstdio>

#include "core/file_reader.h"
#include "core/hdf5_io.h"
#include "core/recorder.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

using namespace daq_studio;

static int failures = 0;
#define NEAR(a, b, tol) CHECK(std::fabs((a) - (b)) <= (tol))
#define CHECK(cond)                                                          \
    do                                                                       \
    {                                                                        \
        if (!(cond))                                                         \
        {                                                                    \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);            \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

static ChannelPtr makeChannel(const QString& name, double rate)
{
    auto c = std::make_shared<Channel>();
    c->id = name;
    c->name = name;
    c->unit = QStringLiteral("V");
    c->sampleRate = rate;
    return c;
}

// Feeds a 1 Hz sine (ch0) and a ramp (ch1) at 1 kS/s for `seconds`, in chunks of 100 samples.
static void feed(Recorder& rec, const std::vector<ChannelPtr>& ch, double seconds, double startTime = 0.0)
{
    const double rate = 1000.0;
    const size_t total = static_cast<size_t>(seconds * rate);
    for (size_t off = 0; off < total; off += 100)
    {
        std::vector<double> t(100), a(100), b(100);
        for (size_t i = 0; i < 100; ++i)
        {
            t[i] = startTime + static_cast<double>(off + i) / rate;
            a[i] = std::sin(2.0 * M_PI * t[i]);
            b[i] = t[i];
        }
        rec.onSamples(ch[0], t.data(), a.data(), 100);
        rec.onSamples(ch[1], t.data(), b.data(), 100);
    }
}

static QStringList readLines(const QString& path)
{
    QFile f(path);
    QStringList lines;
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    return lines;
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    if (argc > 1)
        dir.setAutoRemove(false);
    const QString folder = argc > 1 ? QString::fromLocal8Bit(argv[1]) : dir.path();

    const std::vector<ChannelPtr> ch{makeChannel(QStringLiteral("Sine"), 1000.0), makeChannel(QStringLiteral("Ramp, x"), 1000.0)};

    // --- manual recording, 2 s limit, CSV + TDMS
    {
        Recorder rec;
        RecordSettings s;
        s.folder = folder;
        s.baseName = QStringLiteral("manual");
        s.csv = true;
        s.tdms = true;
        s.hdf5 = hdf5Supported();
        s.maxSeconds = 2.0;
        CHECK(rec.start(ch, s).isEmpty());
        CHECK(rec.state() == Recorder::State::Recording);
        feed(rec, ch, 3.0);
        CHECK(rec.state() == Recorder::State::Idle);  // stopped by the time limit

        QStringList csv;
        for (const auto& f : QDir(folder).entryList({QStringLiteral("manual_*.csv")}))
            csv = readLines(QDir(folder).filePath(f));
        CHECK(csv.size() > 2000);
        CHECK(csv.contains(QStringLiteral("time [s],Sine [V],\"Ramp, x [V]\"")));
        // data row for t = 0.250 -> sin(pi/2) = 1
        bool found = false;
        for (const auto& l : csv)
            if (l.startsWith(QStringLiteral("0.25,1,0.25")))
                found = true;
        CHECK(found);
        CHECK(!QDir(folder).entryList({QStringLiteral("manual_*.tdms")}).isEmpty());

        // read both files back
        std::vector<const char*> patterns = {"manual_*.csv", "manual_*.tdms"};
        if (hdf5Supported())
            patterns.push_back("manual_*.h5");
        for (const char* pattern : patterns)
        {
            const auto names = QDir(folder).entryList({QString::fromLatin1(pattern)});
            CHECK(!names.isEmpty());
            std::vector<LoadedChannel> loaded;
            const QString error = readRecording(QDir(folder).filePath(names.value(0)), loaded);
            CHECK(error.isEmpty());
            CHECK(loaded.size() == 2);
            if (loaded.size() == 2)
            {
                CHECK(loaded[0].name == QStringLiteral("Sine"));
                CHECK(loaded[1].name == QStringLiteral("Ramp, x"));
                CHECK(loaded[0].unit == QStringLiteral("V"));
                CHECK(loaded[0].v.size() >= 2000 && loaded[0].v.size() <= 2100);
                NEAR(loaded[0].sampleRate, 1000.0, 1e-6);
                NEAR(loaded[0].v[250], 1.0, 1e-6);
                NEAR(loaded[1].v[1500], 1.5, 1e-9);
                NEAR(loaded[0].t[250], 0.25, 1e-9);
            }
        }
    }

    // --- splitting long recordings into parts: no sample may be lost or doubled at the cuts
    for (const bool bySize : {false, true})
    {
        Recorder rec;
        RecordSettings s;
        s.folder = folder;
        s.baseName = bySize ? QStringLiteral("splitsize") : QStringLiteral("splittime");
        s.csv = true;
        s.hdf5 = hdf5Supported();
        s.writeInfo = true;
        if (bySize)
            s.splitBytes = 20000;
        else
            s.splitSeconds = 1.0;
        CHECK(rec.start(ch, s).isEmpty());
        feed(rec, ch, 3.5);
        rec.stop();
        std::vector<const char*> patterns = {bySize ? "splitsize_*_part*.csv" : "splittime_*_part*.csv"};
        if (hdf5Supported())
            patterns.push_back(bySize ? "splitsize_*_part*.h5" : "splittime_*_part*.h5");
        for (const char* pattern : patterns)
        {
            auto names = QDir(folder).entryList({QString::fromLatin1(pattern)}, QDir::Files, QDir::Name);
            CHECK(names.size() >= 2);
            if (!bySize)
                CHECK(names.size() == 4);
            std::vector<double> times, values;
            for (const auto& name : names)
            {
                std::vector<LoadedChannel> loaded;
                CHECK(readRecording(QDir(folder).filePath(name), loaded).isEmpty());
                if (loaded.size() != 2)
                    continue;
                CHECK(loaded[0].t.size() == loaded[1].t.size());
                times.insert(times.end(), loaded[1].t.begin(), loaded[1].t.end());
                values.insert(values.end(), loaded[1].v.begin(), loaded[1].v.end());
            }
            CHECK(times.size() == 3500);
            double worst = 0.0;
            for (size_t i = 0; i < times.size(); ++i)
                worst = std::max(worst, std::fabs(values[i] - times[i]));  // ramp: value == time
            NEAR(worst, 0.0, 1e-6);
            for (size_t i = 1; i < times.size(); ++i)
                if (std::fabs(times[i] - times[i - 1] - 0.001) > 1e-6)
                {
                    CHECK(false);
                    break;
                }
        }
        const auto infos = QDir(folder).entryList({bySize ? "splitsize_*_info.json" : "splittime_*_info.json"});
        CHECK(!infos.isEmpty());
        if (!infos.isEmpty())
        {
            QFile f(QDir(folder).filePath(infos.first()));
            CHECK(f.open(QIODevice::ReadOnly));
            const auto doc = QJsonDocument::fromJson(f.readAll());
            CHECK(doc.object()[QStringLiteral("channels")].toArray().size() == 2);
        }
    }

    // --- missing samples in one channel: the other channel and the time axis must not shift
    {
        Recorder rec;
        RecordSettings s;
        s.folder = folder;
        s.baseName = QStringLiteral("gap");
        s.tdms = true;
        s.hdf5 = hdf5Supported();
        CHECK(rec.start(ch, s).isEmpty());
        for (int block = 0; block < 20; ++block)
        {
            std::vector<double> t(100);
            for (size_t i = 0; i < 100; ++i)
                t[i] = 5.0 + (block * 100 + static_cast<double>(i)) / 1000.0;
            if (block != 7)  // ch0 loses 100 samples; both channels record their own time
                rec.onSamples(ch[0], t.data(), t.data(), 100);
            rec.onSamples(ch[1], t.data(), t.data(), 100);
        }
        CHECK(rec.missingSamples() == 100);
        rec.stop();
        std::vector<const char*> patterns = {"gap_*.csv", "gap_*.tdms"};
        if (hdf5Supported())
            patterns.push_back("gap_*.h5");
        for (const char* pattern : patterns)
        {
            std::vector<LoadedChannel> loaded;
            CHECK(readRecording(QDir(folder).filePath(QDir(folder).entryList({QString::fromLatin1(pattern)}).value(0)), loaded).isEmpty());
            CHECK(loaded.size() == 2);
            if (loaded.size() != 2)
                continue;
            CHECK(loaded[0].t.size() == 1900);
            CHECK(loaded[1].t.size() == 2000);
            double worst = 0.0;
            for (const auto& c : loaded)
                for (size_t i = 0; i < c.t.size(); ++i)
                    worst = std::max(worst, std::fabs(c.v[i] - 5.0 - c.t[i]));
            NEAR(worst, 0.0, 1e-6);
        }
    }

    // --- triggered recording: ramp crosses 1.0 at t = 1 s, pre 0.2 s, post 0.5 s
    {
        Recorder rec;
        RecordSettings s;
        s.folder = folder;
        s.baseName = QStringLiteral("trig");
        s.triggered = true;
        s.triggerChannelId = QStringLiteral("Ramp, x");
        s.triggerLevel = 1.0;
        s.preSeconds = 0.2;
        s.postSeconds = 0.5;
        s.tdms = true;
        CHECK(rec.start(ch, s).isEmpty());
        CHECK(rec.state() == Recorder::State::Armed);
        feed(rec, ch, 0.9);
        CHECK(rec.state() == Recorder::State::Armed);
        feed(rec, ch, 3.0, 0.9);  // continues at t = 0.9
        CHECK(rec.state() == Recorder::State::Idle);
        QStringList csv;
        for (const auto& f : QDir(folder).entryList({QStringLiteral("trig_*.csv")}))
            csv = readLines(QDir(folder).filePath(f));
        // header (4 lines) + ~0.7 s * 1000 rows
        const int rows = static_cast<int>(csv.size()) - 4;
        CHECK(rows > 650 && rows < 750);
        bool negative = false;
        for (const auto& l : csv)
            if (l.startsWith(QStringLiteral("-0.2,")) || l.startsWith(QStringLiteral("-0.199")))
                negative = true;
        CHECK(negative);
        // the TDMS file has no time column: its start offset must place the trigger at t = 0
        std::vector<LoadedChannel> loaded;
        CHECK(readRecording(QDir(folder).filePath(QDir(folder).entryList({QStringLiteral("trig_*.tdms")}).value(0)), loaded).isEmpty());
        CHECK(loaded.size() == 2);
        if (loaded.size() == 2)
        {
            NEAR(loaded[1].t.front(), -0.2, 0.0011);
            NEAR(loaded[1].v.front(), 1.0 + loaded[1].t.front(), 1e-6);
            NEAR(loaded[1].v.back(), 1.0 + loaded[1].t.back(), 1e-6);
        }
    }

    std::printf(failures == 0 ? "RECORDING TEST PASSED (files in %s)\n" : "RECORDING TEST FAILED\n", qPrintable(folder));
    return failures == 0 ? 0 : 1;
}
