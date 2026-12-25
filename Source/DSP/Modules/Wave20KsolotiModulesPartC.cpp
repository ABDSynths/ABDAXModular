#include "Modules/Wave20KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave20Helpers.h"

namespace abd::axmod::dsp {
using namespace wave20ksolotimodules_detail;

void BitcrusherModule::prepare(double, std::uint32_t) noexcept { reset(); }

void BitcrusherModule::reset() noexcept
{
    held_.fill(0.0f);
    phase_.fill(1.0f); // primera muestra siempre se captura
}

void BitcrusherModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::bitcrusher_rate) rate_ = std::clamp(value, 0.02f, 1.0f);
    else if (param == spec::ParamId::bitcrusher_bits) bits_ = std::clamp(static_cast<int>(std::lround(value)), 1, 24);
}

void BitcrusherModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float held = held_[voice]; float phase = phase_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float rateCv = readInput(inputs, 2, voice, i); const float rate = std::clamp(rate_ + rateCv * 0.5f, 0.02f, 1.0f);
            const bool capture = phase >= 1.0f; if (capture) phase -= 1.0f;
            phase += rate * 0.125f; if (phase > 1.0e6f) phase = std::fmod(phase, 1.0f); // rate=1 conserva hold cada 8; rate<1 ralentiza; 0 allocs
            if (capture) held = 0.5f * (readInput(inputs, 0, voice, i) + readInput(inputs, 1, voice, i));
            float out = held;
            if (bits_ < 24)
            {
                const float levels = static_cast<float>(1u << bits_); const float step = 2.0f / (levels - 1.0f); // N=2^bits niveles uniformes
                const float clamped = std::clamp(out, -1.0f, 1.0f); const float last = levels - 1.0f;
                const float quantized = std::floor((clamped + 1.0f) / step + 0.5f);
                out = -1.0f + std::clamp(quantized, 0.0f, last) * step;
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(out);
        }
        held_[voice] = held; phase_[voice] = phase;
    }
}

// ---------------------------------------------------------------------- Mux 8 ---

void Mux8Module::prepare(double, std::uint32_t) noexcept { reset(); }
void Mux8Module::reset() noexcept {}
void Mux8Module::setParam(spec::ParamId, float) noexcept {}

void Mux8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 9);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            // SELECT en voltaje normalizado: 0..1 reparte las ocho entradas.
            const float select = std::clamp(readInput(inputs, 8, voice, i), 0.0f, 1.0f);
            const std::uint32_t index = std::min<std::uint32_t>(7u, static_cast<std::uint32_t>(select * 8.0f));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, static_cast<std::uint16_t>(index), voice, i));
        }
    }
}

// -------------------------------------------------------------- Stereo lowpass ---

void StereoLpModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void StereoLpModule::reset() noexcept
{
    for (auto& voice : state_)
        for (auto& channel : voice) channel.fill(0.0f);
}

void StereoLpModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::stereo_lp_cutoff: cutoff_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::stereo_lp_resonance: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::stereo_lp_fx2: oversample_ = (value >= 0.5f) ? 1.0f : 0.0f; break;
        default: break;
    }
}

void StereoLpModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    outputs[1].activeChannels = channels;

    const double rate = sampleRate_ * (oversample_ > 0.5f ? 2.0 : 1.0);
    const double hz = std::clamp(1000.0 * std::exp2(static_cast<double>(cutoff_) / 12.0), 20.0, rate * 0.4);
    const double g = std::tan(kPi * hz / rate);
    const double k = 1.0 / (0.5 + static_cast<double>(resonance_) * 11.5);
    const float a1 = static_cast<float>(1.0 / (1.0 + g * (g + k)));
    const float a2 = static_cast<float>(g * static_cast<double>(a1));
    const float a3 = static_cast<float>(g * static_cast<double>(a2));
    const int passes = (oversample_ > 0.5f) ? 2 : 1;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t sample = 0; sample < n; ++sample)
        {
            for (std::uint32_t ch = 0; ch < 2; ++ch)
            {
                float ic1 = state_[voice][ch][0];
                float ic2 = state_[voice][ch][1];
                float out = 0.0f;
                const float in = readInput(inputs, static_cast<std::uint16_t>(ch), voice, sample);
                for (int pass = 0; pass < passes; ++pass)
                {
                    const float v3 = in - ic2;
                    const float v1 = a1 * ic1 + a2 * v3;
                    const float v2 = ic2 + a2 * ic1 + a3 * v3;
                    ic1 = 2.0f * v1 - ic1;
                    ic2 = 2.0f * v2 - ic2;
                    out = v2;
                }
                state_[voice][ch][0] = ic1;
                state_[voice][ch][1] = ic2;
                outputs[ch].data[voice][sample] = PortBus::sanitizeSample(out);
            }
        }
    }
}

} // namespace abd::axmod::dsp
