#include "Modules/Wave17KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave17Helpers.h"

namespace abd::axmod::dsp {
using namespace wave17ksolotimodules_detail;

void LfsrSeqModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void LfsrSeqModule::reset() noexcept
{
    state_.fill(1u);
    prevTrig_.fill(0.0f);
    prevReset_.fill(0.0f);
    prevLoad_.fill(0.0f);
}

void LfsrSeqModule::setParam(spec::ParamId, float) noexcept
{
}

void LfsrSeqModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        std::uint32_t state = state_[voice];
        float previousTrig = prevTrig_[voice];
        float previousReset = prevReset_[voice];
        float previousLoad = prevLoad_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trigger = readInput(inputs, 0, voice, i);
            const float resetIn = readInput(inputs, 1, voice, i);
            const float loadIn = readInput(inputs, 3, voice, i);

            if (risingEdge(resetIn, previousReset))
                state = 1u;

            if (risingEdge(loadIn, previousLoad))
            {
                const float value = std::clamp(readInput(inputs, 2, voice, i), 0.0f, 1.0f);
                const auto loaded = static_cast<std::uint32_t>(value * 65534.0f) + 1u;
                state = (loaded == 0u) ? 1u : loaded;
            }

            if (risingEdge(trigger, previousTrig))
            {
                const std::uint32_t bit = parityOf(state & kLfsrSeqTaps);
                state = (state >> 1) | (bit << 15);
            }

            previousTrig = trigger;
            previousReset = resetIn;
            previousLoad = loadIn;
            outputs[0].data[voice][i] = ((state & 1u) != 0u) ? 1.0f : 0.0f;
        }

        state_[voice] = state;
        prevTrig_[voice] = previousTrig;
        prevReset_[voice] = previousReset;
        prevLoad_[voice] = previousLoad;
    }
}

// -------------------------------------------------------------- Mixer 8 to 1 ---

void Mixer8Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void Mixer8Module::reset() noexcept
{
    gain_.fill(0.5f);
}

void Mixer8Module::setParam(spec::ParamId param, float value) noexcept
{
    const float gain = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::mixer_8_gain_1: gain_[0] = gain; break;
        case spec::ParamId::mixer_8_gain_2: gain_[1] = gain; break;
        case spec::ParamId::mixer_8_gain_3: gain_[2] = gain; break;
        case spec::ParamId::mixer_8_gain_4: gain_[3] = gain; break;
        case spec::ParamId::mixer_8_gain_5: gain_[4] = gain; break;
        case spec::ParamId::mixer_8_gain_6: gain_[5] = gain; break;
        case spec::ParamId::mixer_8_gain_7: gain_[6] = gain; break;
        case spec::ParamId::mixer_8_gain_8: gain_[7] = gain; break;
        default: break;
    }
}

void Mixer8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 9);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            double sum = static_cast<double>(readInput(inputs, 0, voice, i));
            for (std::uint16_t channel = 0; channel < 8; ++channel)
            {
                const double in = static_cast<double>(readInput(inputs, static_cast<std::uint16_t>(channel + 1), voice, i));
                sum += in * static_cast<double>(gain_[channel]);
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(sum));
        }
    }
}

// ------------------------------------------------------- Smoothed demultiplexer ---

} // namespace abd::axmod::dsp
