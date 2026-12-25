#include "Modules/Wave18KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave18Helpers.h"

namespace abd::axmod::dsp {
using namespace wave18ksolotimodules_detail;

void SlewLimiterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SlewLimiterModule::reset() noexcept
{
    state_.fill(0.0f);
}

void SlewLimiterModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::slew_limiter_slew)
        slew_ = std::clamp(value, 0.0f, 1.0f);
}

void SlewLimiterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    // De 0,5 ms (casi transparente) a medio segundo (rampas muy lentas) para ir
    // del minimo al maximo de escala.
    const double seconds = 0.0005 + static_cast<double>(slew_) * static_cast<double>(slew_) * 0.5;
    const auto step = static_cast<float>(1.0 / (seconds * sampleRate_));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float state = state_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readInput(inputs, 0, voice, i);
            const float delta = x - state;
            if (std::abs(delta) <= step)
                state = x;
            else
                state += (delta > 0.0f) ? step : -step;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(state);
        }
        state_[voice] = state;
    }
}

// -------------------------------------------------------------- Burst gate ---

void BurstGateModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void BurstGateModule::reset() noexcept
{
    state_.fill(0u);
    tick_.fill(0u);
    prevStart_.fill(0.0f);
    prevStop_.fill(0.0f);
}

void BurstGateModule::setParam(spec::ParamId, float) noexcept
{
}

void BurstGateModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    outputs[0].activeChannels = channels;
    outputs[1].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        std::uint32_t state = state_[voice];
        std::uint32_t tick = tick_[voice];
        float previousStart = prevStart_[voice];
        float previousStop = prevStop_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float start = readInput(inputs, 0, voice, i);
            const float stop = readInput(inputs, 1, voice, i);
            const float pause = readInput(inputs, 2, voice, i);

            if (risingEdge(start, previousStart))
            {
                state = 1u;
                tick = 0u;
            }
            if (risingEdge(stop, previousStop))
            {
                state = 0u;
                tick = 0u;
            }
            previousStart = start;
            previousStop = stop;

            if (state > 0u && pause <= 0.0f)
            {
                ++tick;
                if (tick >= kTickSamples)
                {
                    tick = 0u;
                    ++state;
                }
            }

            outputs[0].data[voice][i] = ((state & 1u) != 0u) ? 1.0f : 0.0f;
            outputs[1].data[voice][i] = static_cast<float>(state >> 1);
        }

        state_[voice] = state;
        tick_[voice] = tick;
        prevStart_[voice] = previousStart;
        prevStop_[voice] = previousStop;
    }
}

// ------------------------------------------------------------ Step counter ---

} // namespace abd::axmod::dsp
