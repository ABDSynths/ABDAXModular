#include "Modules/Wave23Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave23Helpers.h"

namespace abd::axmod::dsp {
using namespace wave23modules_detail;

void SubOctaveModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SubOctaveModule::reset() noexcept
{
    prevIn_.fill(0.0f);
    envelope_.fill(0.0f);
    sub1_.fill(false);
    sub2_.fill(false);
    flip_.fill(false);
}

void SubOctaveModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::sub_octave_blend) blend_ = std::clamp(value, 0.0f, 1.0f);
}

void SubOctaveModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 3, channels);
    const float releaseCoef = static_cast<float>(std::exp(-1.0 / (0.05 * sampleRate_)));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float prev = prevIn_[voice];
        float env = envelope_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i);
            env = std::max(std::fabs(in), env * releaseCoef);
            if (prev < 0.0f && in >= 0.0f)
            {
                sub1_[voice] = !sub1_[voice];
                if (flip_[voice])
                {
                    sub2_[voice] = !sub2_[voice];
                    flip_[voice] = false;
                }
                else
                {
                    flip_[voice] = true;
                }
            }
            prev = in;

            const float amp = std::min(1.0f, env * 20.0f);
            const float s1 = (sub1_[voice] ? 1.0f : -1.0f) * amp;
            const float s2 = (sub2_[voice] ? 1.0f : -1.0f) * amp;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(s1);
            outputs[1].data[voice][i] = PortBus::sanitizeSample(s2);
            outputs[2].data[voice][i] = PortBus::sanitizeSample((1.0f - blend_) * in + blend_ * 0.5f * (s1 + s2));
        }
        prevIn_[voice] = prev;
        envelope_[voice] = env;
    }
}

// ------------------------------------------------------------- Karplus-Strong ---

void KarplusStringModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void KarplusStringModule::reset() noexcept
{
    for (auto& line : lines_) line.fill(0.0f);
    write_.fill(0);
    filtered_.fill(0.0f);
    prevNoise_.fill(0.0f);
    prevTrig_.fill(false);
    for (std::size_t voice = 0; voice < kMaxPolyVoices; ++voice)
        rng_[voice] = 0x1234567u + static_cast<std::uint32_t>(voice) * 0x9E3779B9u;
}

void KarplusStringModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::karplus_string_tune: tune_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::karplus_string_damping: damping_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::karplus_string_brightness: brightness_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::karplus_string_decay: decay_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void KarplusStringModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    const float feedback = 0.9f + 0.098f * decay_;
    const float dampCoef = damping_ * 0.7f;
    const float exciteCoef = 0.15f + 0.85f * brightness_;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float vOct = readInput(inputs, 0, voice, 0);
        const double note = 60.0 + static_cast<double>(tune_) + static_cast<double>(vOct) * 12.0;
        const double freq = 440.0 * std::exp2((note - 69.0) / 12.0);
        const float delaySamples = static_cast<float>(
            std::clamp(sampleRate_ / std::max(20.0, std::min(12000.0, freq)), 2.0, 4064.0));

        auto& line = lines_[voice];
        float filtered = filtered_[voice];
        float noisePrev = prevNoise_[voice];
        std::uint32_t write = write_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool trigNow = isHigh(readInput(inputs, 1, voice, i));
            if (trigNow && !prevTrig_[voice])
            {
                // Excitación: un soplo de ruido filtrado según el brillo.
                const std::uint32_t length = static_cast<std::uint32_t>(delaySamples);
                for (std::uint32_t k = 0; k < length; ++k)
                {
                    const float noise = nextFloat(rng_[voice]) * 2.0f - 1.0f;
                    const float shaped = exciteCoef * noise + (1.0f - exciteCoef) * noisePrev;
                    noisePrev = shaped;
                    line[static_cast<std::size_t>(k)] = shaped * 0.5f;
                }
                write = length;
                filtered = 0.0f;
            }
            prevTrig_[voice] = trigNow;

            float readPos = static_cast<float>(write) - delaySamples;
            if (readPos < 0.0f) readPos += static_cast<float>(kMaxDelay);
            const std::uint32_t index0 = static_cast<std::uint32_t>(readPos) % kMaxDelay;
            const std::uint32_t index1 = (index0 + 1u) % kMaxDelay;
            const float frac = readPos - static_cast<float>(static_cast<std::uint32_t>(readPos));
            const float delayed = line[index0] * (1.0f - frac) + line[index1] * frac;

            filtered = delayed * (1.0f - dampCoef) + filtered * dampCoef;
            line[write] = PortBus::sanitizeSample(filtered * feedback);
            write = (write + 1u) % kMaxDelay;

            outputs[0].data[voice][i] = PortBus::sanitizeSample(delayed * 0.9f);
        }

        filtered_[voice] = filtered;
        prevNoise_[voice] = noisePrev;
        write_[voice] = write;
    }
}

} // namespace abd::axmod::dsp
