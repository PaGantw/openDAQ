#include "core/math_engine.h"
#include <QObject>

#include <algorithm>

namespace daq_studio
{

namespace
{

QString signatureOf(const Channel& c)
{
    return QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
        .arg(c.mathExpression, c.mathInputs.join(QLatin1Char(',')), c.mathFilterType)
        .arg(c.mathFilterCutoff)
        .arg(c.mathFilterCutoff2)
        .arg(c.mathFilterOrder)
        .arg(c.mathWindow)
        .arg(c.sampleRate);
}

}  // namespace

MathEngine::MathEngine(ChannelRegistry& registry, AcquisitionEngine& engine)
    : registry_(registry)
    , engine_(engine)
{
}

void MathEngine::reset()
{
    std::lock_guard<std::mutex> lock(mutex_);
    states_.clear();
}

QString MathEngine::validate(const Channel& channel)
{
    if (channel.mathInputs.isEmpty())
        return QObject::tr("請選擇至少一個輸入通道");
    Expression e;
    const QString expr = channel.mathExpression.trimmed().isEmpty() ? QStringLiteral("a") : channel.mathExpression;
    return e.parse(expr, static_cast<int>(channel.mathInputs.size()));
}

void MathEngine::onSamples(const ChannelPtr& channel, const double* t, const double* v, size_t n)
{
    struct Output
    {
        ChannelPtr channel;
        std::vector<double> t, v;
    };
    std::vector<Output> outputs;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        for (const auto& math : registry_.channels())
        {
            if (!math->isMath || !math->enabled)
                continue;
            const int slot = math->mathInputs.indexOf(channel->id);
            if (slot < 0)
                continue;

            State& state = states_[math->id];
            const QString signature = signatureOf(*math);
            if (state.signature != signature)
            {
                state = State();
                state.signature = signature;
                const QString expr = math->mathExpression.trimmed().isEmpty() ? QStringLiteral("a") : math->mathExpression;
                if (!state.expression.parse(expr, static_cast<int>(math->mathInputs.size())).isEmpty())
                    continue;
                state.inputs.resize(static_cast<size_t>(math->mathInputs.size()));
            }
            if (!state.expression.valid())
                continue;
            if (static_cast<size_t>(slot) >= state.inputs.size())
                continue;

            auto& in = state.inputs[static_cast<size_t>(slot)];
            in.t.insert(in.t.end(), t, t + n);
            in.v.insert(in.v.end(), v, v + n);

            size_t ready = SIZE_MAX;
            for (const auto& i : state.inputs)
                ready = std::min(ready, i.t.size());
            if (ready == 0 || ready == SIZE_MAX)
                continue;

            if (!state.filter)
            {
                // sample rate of the result: rate of the first input channel (or estimated from its time stamps)
                double rate = 0.0;
                if (const auto first = registry_.find(math->mathInputs.value(0)))
                    rate = first->sampleRate;
                if (rate <= 0.0 && state.inputs[0].t.size() > 1)
                {
                    const double dt = (state.inputs[0].t.back() - state.inputs[0].t.front()) / static_cast<double>(state.inputs[0].t.size() - 1);
                    rate = dt > 0.0 ? 1.0 / dt : 0.0;
                }
                state.rate = rate;
                math->sampleRate = rate;
                state.filter = std::make_unique<Filter>(filterTypeFromString(math->mathFilterType), rate, math->mathFilterCutoff,
                                                        math->mathFilterCutoff2, math->mathFilterOrder, math->mathWindow);
            }

            Output out;
            out.channel = math;
            out.t.resize(ready);
            out.v.resize(ready);
            std::vector<double> vars(state.inputs.size());
            for (size_t k = 0; k < ready; ++k)
            {
                for (size_t i = 0; i < state.inputs.size(); ++i)
                    vars[i] = state.inputs[i].v[k];
                out.t[k] = state.inputs[0].t[k];
                out.v[k] = state.filter->process(state.expression.evaluate(vars.data()));
            }
            for (auto& i : state.inputs)
            {
                i.t.erase(i.t.begin(), i.t.begin() + static_cast<std::ptrdiff_t>(ready));
                i.v.erase(i.v.begin(), i.v.begin() + static_cast<std::ptrdiff_t>(ready));
            }
            outputs.push_back(std::move(out));
        }
    }
    // publish outside the lock: sinks (including this one, for chained math channels) run synchronously
    for (auto& o : outputs)
        engine_.publish(o.channel, o.t.data(), o.v.data(), o.t.size());
}

}  // namespace daq_studio
