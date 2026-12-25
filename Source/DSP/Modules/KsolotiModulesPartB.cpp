#include "Modules/KsolotiModules.h"
#include "Modules/KsolotiModulesHelpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace ksoloti_detail;

void TiarSelfPmModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void TiarSelfPmModule::reset() noexcept
{
    phase_.fill(0.0);
    lastOut_.fill(0.0f);
}

void TiarSelfPmModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::tiar_selfpm_coarse)
        coarseSemitones_ = std::clamp(value, -24.0f, 24.0f);
    else if (param == spec::ParamId::tiar_selfpm_fb_amt)
        feedback_ = std::clamp(value, 0.0f, 1.0f);
}

void TiarSelfPmModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        float last = lastOut_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vOct = readInput(inputs, 0, voice, i);
            const float fm = readInput(inputs, 1, voice, i) * 0.5f;
            const double note = 60.0 + static_cast<double>(coarseSemitones_) + static_cast<double>(vOct) * 12.0;
            const double hz = 440.0 * std::exp2((note - 69.0) / 12.0);
            const double inc = std::clamp(hz / sampleRate_, 0.0, 0.45);

            float sum = 0.0f;
            for (int sub = 0; sub < 2; ++sub)
            {
                const double modulated = phase + static_cast<double>(last) * static_cast<double>(feedback_) * 0.9
                    + static_cast<double>(fm);
                const float out = static_cast<float>(std::sin(kTwoPi * modulated));
                last = out;
                sum += out;

                phase += inc * 0.5;
                if (phase >= 1.0) phase -= std::floor(phase);
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(sum * 0.5f);
        }
        phase_[voice] = phase;
        lastOut_[voice] = last;
    }
}

void DrjMultiLfoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void DrjMultiLfoModule::reset() noexcept
{
    phase_.fill(0.0);
    prevReset_.fill(0.0f);
    for (float& held : held_) held = nextRandom();
}

void DrjMultiLfoModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::drj_multi_lfo_rate)
        rateHz_ = std::clamp(value, 0.01f, 40.0f);
    else if (param == spec::ParamId::drj_multi_lfo_shape)
        shape_ = std::clamp(static_cast<int>(std::lround(value)), 0, 4);
    else if (param == spec::ParamId::drj_multi_lfo_phase)
        phaseOffset_ = std::clamp(value, 0.0f, 1.0f);
}

float DrjMultiLfoModule::nextRandom() noexcept
{
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    const float unit = static_cast<float>(rngState_ & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
    return unit * 2.0f - 1.0f;
}

float DrjMultiLfoModule::shapeValue(int shape, double phase, float held) noexcept
{
    switch (shape)
    {
        case 0:
            return static_cast<float>(std::sin(kTwoPi * phase));
        case 1:
            return static_cast<float>(1.0 - 4.0 * std::abs(phase - 0.5));
        case 2:
            return static_cast<float>(2.0 * phase - 1.0);
        case 3:
            return phase < 0.5 ? 1.0f : -1.0f;
        case 4:
            return held;
        default:
            return 0.0f;
    }
}

void DrjMultiLfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    const double increment = static_cast<double>(rateHz_) / sampleRate_;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        float held = held_[voice];
        float prevReset = prevReset_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float reset = readInput(inputs, 0, voice, i);
            if (reset > 0.5f && prevReset <= 0.5f)
            {
                phase = 0.0;
                held = nextRandom();
            }
            prevReset = reset;

            double p = phase + static_cast<double>(phaseOffset_)
                + static_cast<double>(readInput(inputs, 1, voice, i));
            p -= std::floor(p);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(shapeValue(shape_, p, held));

            phase += increment;
            if (phase >= 1.0)
            {
                phase -= std::floor(phase);
                held = nextRandom();
            }
        }
        phase_[voice] = phase;
        held_[voice] = held;
        prevReset_[voice] = prevReset;
    }
}

} // namespace abd::axmod::dsp
