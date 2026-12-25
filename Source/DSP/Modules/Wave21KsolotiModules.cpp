#include "Modules/Wave21KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave21Helpers.h"

namespace abd::axmod::dsp {
using namespace wave21ksolotimodules_detail;

void BandpassModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void BandpassModule::reset() noexcept
{
    for (auto& voice : ic_) voice.fill(0.0f);
}

void BandpassModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::bandpass_pitch: pitch_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::bandpass_reso: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void BandpassModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        // El objeto original recalcula los coeficientes a ritmo de bloque.
        const float semitones = pitch_ + readInput(inputs, 1, voice, 0) * 24.0f;
        const float reso = resonance_ + readInput(inputs, 2, voice, 0);
        const SvfCoefs c = svfCoefs(cutoffFromSemitones(semitones), reso, sampleRate_);
        float ic1 = ic_[voice][0];
        float ic2 = ic_[voice][1];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i);
            const float v3 = in - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            // La rama de paso banda con ganancia unitaria en el pico.
            outputs[0].data[voice][i] = PortBus::sanitizeSample(v1 * c.damping);
        }

        ic_[voice][0] = PortBus::sanitizeSample(ic1);
        ic_[voice][1] = PortBus::sanitizeSample(ic2);
    }
}

// ------------------------------------------------------------------- Highpass ---

void HighpassModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void HighpassModule::reset() noexcept
{
    for (auto& voice : ic_) voice.fill(0.0f);
}

void HighpassModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::highpass_pitch: pitch_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::highpass_reso: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void HighpassModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float semitones = pitch_ + readInput(inputs, 1, voice, 0) * 24.0f;
        const float reso = resonance_ + readInput(inputs, 2, voice, 0);
        const SvfCoefs c = svfCoefs(cutoffFromSemitones(semitones), reso, sampleRate_);
        float ic1 = ic_[voice][0];
        float ic2 = ic_[voice][1];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i);
            const float v3 = in - ic2;
            const float v1 = c.a1 * ic1 + c.a2 * v3;
            const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(in - c.damping * v1 - v2);
        }

        ic_[voice][0] = PortBus::sanitizeSample(ic1);
        ic_[voice][1] = PortBus::sanitizeSample(ic2);
    }
}

// ------------------------------------------------------------- Parametric EQ ---

void ParaEqModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void ParaEqModule::reset() noexcept
{
    for (auto& voice : z_)
        for (auto& channel : voice) channel.fill(0.0f);
}

void ParaEqModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::para_eq_pitch: pitch_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::para_eq_reso: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::para_eq_gain: gain_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::para_eq_fx2: doubleFreq_ = (value >= 0.5f) ? 1.0f : 0.0f; break;
        case spec::ParamId::para_eq_on: bypass_ = (value < 0.5f); break;
        default: break;
    }
}

void ParaEqModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 2, channels);

    if (bypass_)
    {
        for (std::uint32_t voice = 0; voice < channels; ++voice)
        {
            for (std::uint32_t i = 0; i < n; ++i)
            {
                outputs[0].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, 0, voice, i));
                outputs[1].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, 1, voice, i));
            }
        }
        return;
    }

    // Banda de pico tipo RBJ: el conmutador Fx2 dobla la frecuencia central.
    const double hz = cutoffFromSemitones(pitch_ + (doubleFreq_ > 0.5f ? 12.0f : 0.0f));
    const double rate = sampleRate_;
    const double w0 = 2.0 * kPi * std::clamp(hz, 20.0, rate * 0.45) / rate;
    const double q = 0.5 + static_cast<double>(resonance_) * 11.5;
    const double alpha = std::sin(w0) / (2.0 * q);
    const double a = std::pow(10.0, static_cast<double>(gain_) * 0.5);
    const double a0 = 1.0 + alpha / a;
    const double b0 = (1.0 + alpha * a) / a0;
    const double b1 = (-2.0 * std::cos(w0)) / a0;
    const double b2 = (1.0 - alpha * a) / a0;
    const double a1 = (-2.0 * std::cos(w0)) / a0;
    const double a2 = (1.0 - alpha / a) / a0;
    coefs_ = { static_cast<float>(b0), static_cast<float>(b1), static_cast<float>(b2),
               static_cast<float>(a1), static_cast<float>(a2) };

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t ch = 0; ch < 2; ++ch)
        {
            float z1 = z_[voice][ch][0];
            float z2 = z_[voice][ch][1];
            for (std::uint32_t i = 0; i < n; ++i)
            {
                const float in = readInput(inputs, static_cast<std::uint16_t>(ch), voice, i);
                const float out = coefs_[0] * in + z1;
                z1 = coefs_[1] * in - coefs_[3] * out + z2;
                z2 = coefs_[2] * in - coefs_[4] * out;
                outputs[ch].data[voice][i] = PortBus::sanitizeSample(out);
            }
            z_[voice][ch][0] = PortBus::sanitizeSample(z1);
            z_[voice][ch][1] = PortBus::sanitizeSample(z2);
        }
    }
}

// --------------------------------------------------------------------- Phasor ---

void PhasorModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void PhasorModule::reset() noexcept { phase_.fill(0.0); }

void PhasorModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::phasor_pitch) pitch_ = std::clamp(value, -24.0f, 24.0f);
}

void PhasorModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(pitch_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            const double increment = hzFromNote(note) / sampleRate_
                                     + static_cast<double>(readInput(inputs, 1, voice, i));
            phase += increment;
            phase -= std::floor(phase);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(phase));
        }
        phase_[voice] = phase;
    }
}

// ------------------------------------------------------------ AHD envelope ---

} // namespace abd::axmod::dsp
