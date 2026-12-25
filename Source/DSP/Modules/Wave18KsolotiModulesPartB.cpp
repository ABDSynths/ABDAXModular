#include "Modules/Wave18KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave18Helpers.h"

namespace abd::axmod::dsp {
using namespace wave18ksolotimodules_detail;

void StepCounterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void StepCounterModule::reset() noexcept
{
    count_.fill(0);
    prevInc_.fill(0.0f);
    prevDec_.fill(0.0f);
    prevReset_.fill(0.0f);
}

void StepCounterModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::step_counter_maximum)
        maximum_ = std::clamp(static_cast<std::int32_t>(std::lround(value)), 1, 64);
}

void StepCounterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    outputs[0].activeChannels = channels;
    outputs[1].activeChannels = channels;

    const std::int32_t maximum = std::max<std::int32_t>(1, maximum_);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        std::int32_t count = count_[voice];
        float previousInc = prevInc_[voice];
        float previousDec = prevDec_[voice];
        float previousReset = prevReset_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float inc = readInput(inputs, 0, voice, i);
            const float dec = readInput(inputs, 1, voice, i);
            const float reset = readInput(inputs, 2, voice, i);
            bool carry = false;

            if (risingEdge(inc, previousInc))
            {
                ++count;
                if (count >= maximum)
                {
                    count = 0;
                    carry = true;
                }
            }
            if (risingEdge(dec, previousDec))
            {
                --count;
                if (count < 0)
                {
                    count = maximum - 1;
                    carry = true;
                }
            }
            if (risingEdge(reset, previousReset))
                count = 0;

            previousInc = inc;
            previousDec = dec;
            previousReset = reset;

            outputs[0].data[voice][i] = static_cast<float>(count);
            outputs[1].data[voice][i] = carry ? 1.0f : 0.0f;
        }

        count_[voice] = count;
        prevInc_[voice] = previousInc;
        prevDec_[voice] = previousDec;
        prevReset_[voice] = previousReset;
    }
}

// ------------------------------------------------------------ Gate decoder ---

void GateDecoderModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void GateDecoderModule::reset() noexcept
{
}

void GateDecoderModule::setParam(spec::ParamId, float) noexcept
{
}

void GateDecoderModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    for (std::uint16_t out = 0; out < 9; ++out)
        outputs[out].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float indexSignal = std::clamp(readInput(inputs, 0, voice, i), 0.0f, 1.0f);
            const int raw = static_cast<int>(indexSignal * 8.0f);
            const int selected = std::min(7, raw);
            for (std::uint16_t out = 0; out < 8; ++out)
                outputs[out].data[voice][i] = (static_cast<int>(out) == selected) ? 1.0f : 0.0f;
            // Cadena: el indice sobrante, normalizado, para encadenar decodificadores.
            const float chain = std::clamp(static_cast<float>(raw - 8) / 8.0f, 0.0f, 1.0f);
            outputs[8].data[voice][i] = chain;
        }
    }
}

// -------------------------------------------------------------------- Delta ---

void DeltaModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void DeltaModule::reset() noexcept
{
    previous_.fill(0.0f);
}

void DeltaModule::setParam(spec::ParamId, float) noexcept
{
}

void DeltaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float previous = previous_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readInput(inputs, 0, voice, i);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(x - previous);
            previous = x;
        }
        previous_[voice] = previous;
    }
}

} // namespace abd::axmod::dsp
