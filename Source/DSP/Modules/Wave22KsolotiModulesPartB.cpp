#include "Modules/Wave22KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave22Helpers.h"

namespace abd::axmod::dsp {
using namespace wave22ksolotimodules_detail;

void PolarizerModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void PolarizerModule::reset() noexcept {}

void PolarizerModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::polarizer_inv) invert_ = std::clamp(value, -1.0f, 1.0f);
}

void PolarizerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float amount = std::clamp(invert_ + readInput(inputs, 1, voice, i), -1.0f, 1.0f);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, 0, voice, i) * amount);
        }
    }
}

// ------------------------------------------------------------- Pulse stretcher ---

void PulseStretchModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void PulseStretchModule::reset() noexcept
{
    remaining_.fill(0.0f);
    trigHigh_.fill(false);
}

void PulseStretchModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::pulse_stretch_length) length_ = std::clamp(value, 0.001f, 4.0f);
}

void PulseStretchModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    const float seconds = static_cast<float>(blockSeconds(ctx, n));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const bool trigNow = isHigh(readInput(inputs, 0, voice, 0));
        if (trigNow && !trigHigh_[voice]) remaining_[voice] = length_;
        trigHigh_[voice] = trigNow;

        const float gate = remaining_[voice] > 0.0f ? 1.0f : 0.0f;
        remaining_[voice] = std::max(0.0f, remaining_[voice] - seconds);
        for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[voice][i] = gate;
    }
}

// ------------------------------------------------------------------- HD env ---

void HdEnvModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void HdEnvModule::reset() noexcept { value_.fill(0.0f); }

void HdEnvModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::hd_env_decay) decay_ = std::clamp(value, 0.005f, 8.0f);
}

void HdEnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float value = value_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool gate = isHigh(readInput(inputs, 0, voice, i));
            if (gate)
            {
                value = 1.0f;
            }
            else
            {
                // El CV de decaimiento alarga o acorta el tiempo en +/-4 octavas.
                const float module = std::exp2(-std::clamp(readInput(inputs, 1, voice, i), -1.0f, 1.0f) * 4.0f);
                const float seconds = std::clamp(decay_ * module, 0.005f, 16.0f);
                value = std::max(0.0f, value - static_cast<float>(1.0 / (static_cast<double>(seconds) * sampleRate_)));
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(value);
        }
        value_[voice] = value;
    }
}

// --------------------------------------------------------------- CV accumulator ---

void CvAccumulatorModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void CvAccumulatorModule::reset() noexcept
{
    total_.fill(0.0f);
    trigHigh_.fill(false);
    resetHigh_.fill(false);
}

void CvAccumulatorModule::setParam(spec::ParamId, float) noexcept {}

void CvAccumulatorModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const bool addNow = isHigh(readInput(inputs, 1, voice, 0));
        const bool resetNow = isHigh(readInput(inputs, 2, voice, 0));

        if (addNow && !trigHigh_[voice])
            total_[voice] = std::clamp(total_[voice] + readInput(inputs, 0, voice, 0), -1.0f, 1.0f);
        if (resetNow && !resetHigh_[voice]) total_[voice] = 0.0f;

        trigHigh_[voice] = addNow;
        resetHigh_[voice] = resetNow;

        const float out = total_[voice];
        for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[voice][i] = out;
    }
}

} // namespace abd::axmod::dsp
