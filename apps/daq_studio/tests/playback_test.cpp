// Loads a recorded file into the playback page and checks the statistics of the visible range.
#include <QApplication>
#include <QDir>
#include <QTemporaryDir>

#include <cmath>
#include <cstdio>

#include "core/recorder.h"
#include "ui/playback_page.h"
#include "ui/yt_plot_widget.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

using namespace daq_studio;

static int failures = 0;
#define CHECK(cond)                                                  \
    do                                                               \
    {                                                                \
        if (!(cond))                                                 \
        {                                                            \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);    \
            ++failures;                                              \
        }                                                            \
    } while (0)

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QTemporaryDir dir;

    auto channel = std::make_shared<Channel>();
    channel->id = QStringLiteral("sine");
    channel->name = QStringLiteral("Sine");
    channel->unit = QStringLiteral("V");
    channel->sampleRate = 1000.0;

    Recorder recorder;
    RecordSettings settings;
    settings.folder = dir.path();
    settings.baseName = QStringLiteral("play");
    settings.csv = true;
    settings.tdms = true;
    CHECK(recorder.start({channel}, settings).isEmpty());
    for (int chunk = 0; chunk < 20; ++chunk)  // 2 s of a 1 Hz sine with amplitude 1
    {
        std::vector<double> t(100), v(100);
        for (int i = 0; i < 100; ++i)
        {
            t[i] = (chunk * 100 + i) / 1000.0;
            v[i] = std::sin(2.0 * M_PI * t[i]);
        }
        recorder.onSamples(channel, t.data(), v.data(), 100);
    }
    recorder.stop();

    for (const char* pattern : {"play_*.csv", "play_*.tdms"})
    {
        PlaybackPage page;
        page.resize(1000, 700);
        page.show();
        const auto files = QDir(dir.path()).entryList({QString::fromLatin1(pattern)});
        CHECK(files.size() == 1);
        const QString error = page.load(QDir(dir.path()).filePath(files.value(0)));
        CHECK(error.isEmpty());
        const auto rows = page.rows();
        CHECK(rows.size() == 1);
        if (rows.size() == 1)
        {
            CHECK(rows[0].name == QStringLiteral("Sine"));
            CHECK(rows[0].count > 1900);
            CHECK(std::fabs(rows[0].max - 1.0) < 0.01);
            CHECK(std::fabs(rows[0].min + 1.0) < 0.01);
            CHECK(std::fabs(rows[0].rms - 0.7071) < 0.02);
            CHECK(std::fabs(rows[0].pp - 2.0) < 0.02);
            CHECK(std::fabs(rows[0].mean) < 0.02);
        }
    }
    PlaybackPage bad;
    CHECK(!bad.load(QDir(dir.path()).filePath(QStringLiteral("missing.csv"))).isEmpty());

    std::printf(failures == 0 ? "PLAYBACK TEST PASSED\n" : "PLAYBACK TEST FAILED\n");
    return failures == 0 ? 0 : 1;
}
