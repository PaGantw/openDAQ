// Tests for formulas, filters and the FFT. No openDAQ device needed.
#include <QCoreApplication>

#include <cmath>
#include <cstdio>

#include "core/alarm_monitor.h"
#include "core/channel_registry.h"
#include "core/dsp.h"
#include "core/math_engine.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#ifndef M_E
#define M_E 2.71828182845904523536
#endif

using namespace daq_studio;

static int failures = 0;
#define CHECK(cond)                                                       \
    do                                                                    \
    {                                                                     \
        if (!(cond))                                                      \
        {                                                                 \
            std::printf("FAILED line %d: %s\n", __LINE__, #cond);         \
            ++failures;                                                   \
        }                                                                 \
    } while (0)
#define NEAR(a, b, tol) CHECK(std::fabs((a) - (b)) <= (tol))

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);

    // --- expressions
    {
        Expression e;
        CHECK(e.parse(QStringLiteral("a * 2 + b ^ 2"), 2).isEmpty());
        const double v[2] = {3.0, 4.0};
        NEAR(e.evaluate(v), 22.0, 1e-12);
        CHECK(e.parse(QStringLiteral("-sqrt(a*a + b*b) / 2 + max(a, b) - 2^-1"), 2).isEmpty());
        NEAR(e.evaluate(v), -2.5 + 4.0 - 0.5, 1e-12);
        CHECK(e.parse(QStringLiteral("2*pi*1e3"), 0).isEmpty());
        NEAR(e.evaluate(v), 2 * M_PI * 1000, 1e-9);
        CHECK(!e.parse(QStringLiteral("a +"), 1).isEmpty());
        CHECK(!e.parse(QStringLiteral("foo(a)"), 1).isEmpty());
        CHECK(!e.parse(QStringLiteral("c + 1"), 2).isEmpty());  // c has no input
        CHECK(!e.parse(QStringLiteral("(a"), 1).isEmpty());
    }

    // --- low-pass: 10 Hz passes, 400 Hz is attenuated (fs = 2 kHz, fc = 50 Hz, 4th order)
    {
        const double fs = 2000.0;
        Filter f(FilterType::LowPass, fs, 50.0, 0.0, 4, 0);
        double maxLow = 0, maxHigh = 0;
        for (int i = 0; i < 4000; ++i)
        {
            const double t = i / fs;
            const double y = f.process(std::sin(2 * M_PI * 10 * t));
            if (i > 2000)
                maxLow = std::max(maxLow, std::fabs(y));
        }
        Filter g(FilterType::LowPass, fs, 50.0, 0.0, 4, 0);
        for (int i = 0; i < 4000; ++i)
        {
            const double y = g.process(std::sin(2 * M_PI * 400 * i / fs));
            if (i > 2000)
                maxHigh = std::max(maxHigh, std::fabs(y));
        }
        NEAR(maxLow, 1.0, 0.02);
        CHECK(maxHigh < 0.001);
    }
    // --- high-pass removes DC
    {
        Filter f(FilterType::HighPass, 1000.0, 5.0, 0.0, 2, 0);
        double y = 0;
        for (int i = 0; i < 5000; ++i)
            y = f.process(3.0);
        NEAR(y, 0.0, 1e-3);
    }
    // --- moving average, integral, derivative
    {
        Filter ma(FilterType::MovingAverage, 100.0, 0, 0, 2, 4);
        double y = 0;
        for (int i = 0; i < 8; ++i)
            y = ma.process(i % 2 ? 2.0 : 0.0);
        NEAR(y, 1.0, 1e-12);
        Filter in(FilterType::Integral, 10.0, 0, 0, 2, 1);
        for (int i = 0; i < 101; ++i)
            y = in.process(2.0);  // 10 s at 2 V
        NEAR(y, 20.0, 1e-9);
        Filter d(FilterType::Derivative, 10.0, 0, 0, 2, 1);
        d.process(0.0);
        NEAR(d.process(0.5), 5.0, 1e-12);
    }
    // --- FFT: 100 Hz sine, amplitude 2, fs = 1024, N = 1024 -> bin 100 has amplitude 2 (Hann window corrected)
    {
        const size_t n = 1024;
        std::vector<double> x(n);
        for (size_t i = 0; i < n; ++i)
            x[i] = 5.0 + 2.0 * std::sin(2 * M_PI * 100.0 * static_cast<double>(i) / 1024.0);
        for (auto w : {FftWindow::Rectangular, FftWindow::Hann, FftWindow::Hamming, FftWindow::Blackman, FftWindow::FlatTop})
        {
            const auto spec = amplitudeSpectrum(x.data(), n, w);
            CHECK(spec.size() == n / 2 + 1);
            size_t peak = 0;
            for (size_t k = 1; k < spec.size(); ++k)
                if (spec[k] > spec[peak])
                    peak = k;
            CHECK(peak == 100);
            NEAR(spec[100], 2.0, 0.01);
            NEAR(spec[0], 0.0, 1e-9);  // mean removed
        }
        CHECK(largestPowerOfTwoAtMost(1000) == 512);
    }

    // --- alarms: limits -1..1, a signal going to 2 and coming back, then to -3 (only enabled channels are watched)
    {
        ChannelRegistry registry;
        AlarmMonitor monitor(registry);
        auto ch = std::make_shared<Channel>();
        ch->id = QStringLiteral("x");
        ch->name = QStringLiteral("X");
        ch->alarmEnabled = true;
        ch->alarmLow = -1.0;
        ch->alarmHigh = 1.0;
        const double t[8] = {0, 1, 2, 3, 4, 5, 6, 7};
        const double v[8] = {0, 0.5, 2.0, 3.0, 0.0, -3.0, -4.0, 0.0};
        monitor.onSamples(ch, t, v, 8);
        const auto events = monitor.events();
        CHECK(events.size() == 4);  // high raised, cleared, low raised, cleared
        if (events.size() == 4)
        {
            CHECK(!events[0].cleared && events[0].high && events[0].seconds == 2.0);
            CHECK(events[1].cleared && events[1].value == 3.0);  // worst value while it was active
            CHECK(!events[2].cleared && !events[2].high);
            CHECK(events[3].cleared && events[3].value == -4.0);
        }
        CHECK(monitor.activeCount() == 0);
        ch->alarmEnabled = false;
        monitor.clearEvents();
        monitor.onSamples(ch, t, v, 8);
        CHECK(monitor.events().empty());
    }

    // --- alarms with hysteresis and delay: a signal wobbling around the upper limit
    {
        ChannelRegistry registry;
        AlarmMonitor monitor(registry);
        auto ch = std::make_shared<Channel>();
        ch->id = QStringLiteral("y");
        ch->name = QStringLiteral("Y");
        ch->alarmEnabled = true;
        ch->alarmLow = -1.0;
        ch->alarmHigh = 1.0;
        const double t[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        const double v[10] = {0.9, 1.1, 0.9, 1.1, 0.9, 1.1, 0.9, 0.0, 1.5, 0.0};
        monitor.onSamples(ch, t, v, 10);
        CHECK(monitor.events().size() == 8);  // plain: raised and cleared at every wobble, plus the last excursion
        monitor.clearEvents();
        monitor.reset();
        monitor.setHysteresisPercent(10.0);  // span 2 -> must come back below 0.8
        monitor.onSamples(ch, t, v, 10);
        CHECK(monitor.events().size() == 4);  // one alarm from t=1 to t=7, another from t=8 to t=9
        monitor.clearEvents();
        monitor.reset();
        monitor.setHysteresisPercent(0.0);
        monitor.setDelaySeconds(1.5);  // 1.1 never lasts 1.5 s
        monitor.onSamples(ch, t, v, 10);
        CHECK(monitor.events().empty());
        const double t2[4] = {0, 1, 2, 3};
        const double v2[4] = {0.0, 1.5, 1.6, 1.7};
        monitor.reset();
        monitor.onSamples(ch, t2, v2, 4);
        CHECK(monitor.events().size() == 1 && monitor.events()[0].seconds == 1.0);  // starts at the first sample outside

        // large hysteresis: only the exceeded limit counts, and a jump from above to below is a new alarm
        monitor.clearEvents();
        monitor.reset();
        monitor.setDelaySeconds(0.0);
        monitor.setHysteresisPercent(50.0);
        const double v3[4] = {1.5, 0.3, -0.5, 0.0};
        monitor.onSamples(ch, t2, v3, 4);
        CHECK(monitor.events().size() == 2 && monitor.activeChannels().isEmpty());
        monitor.clearEvents();
        monitor.reset();
        const double v4[4] = {1.5, -1.5, -1.4, 0.5};
        monitor.onSamples(ch, t2, v4, 4);
        const auto jump = monitor.events();
        CHECK(jump.size() == 4 && jump[1].cleared && !jump[2].high && !jump[2].cleared && jump[3].cleared);
    }

    std::printf(failures == 0 ? "DSP TEST PASSED\n" : "DSP TEST FAILED\n");
    return failures == 0 ? 0 : 1;
}
