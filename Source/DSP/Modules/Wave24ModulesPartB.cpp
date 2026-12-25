#include "Modules/Wave24Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave24Helpers.h"

namespace abd::axmod::dsp {
using namespace wave24modules_detail;

void MultiladderModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MultiladderModule::reset() noexcept
{
    for (auto& voice : stages_) voice.fill(0.0f);
    feedback_.fill(0.0f);
}

void MultiladderModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::multiladder_cutoff: cutoff_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::multiladder_spread: spread_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::multiladder_resonance: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void MultiladderModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, channels);

    const float sr = static_cast<float>(sampleRate_ > 1000.0 ? sampleRate_ : 48000.0);
    const float cutoffCv = readInput(inputs, 1, 0, 0);
    const float spreadCv = readInput(inputs, 2, 0, 0);
    const float resCv = readInput(inputs, 3, 0, 0);

    const float cut = std::clamp(cutoff_ + cutoffCv * 0.5f, 0.0f, 1.0f);
    const float spread = std::clamp(spread_ + spreadCv, 0.0f, 1.0f);
    const float res = std::clamp(resonance_ + resCv, 0.0f, 0.96f);

    float g[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    for (int stage = 0; stage < 4; ++stage)
    {
        const float base = 40.0f * std::pow(400.0f, cut);
        const float hz = std::clamp(base * (1.0f + spread * 1.6f * static_cast<float>(stage)), 20.0f, sr * 0.45f);
        g[stage] = std::tan(3.14159265f * hz / sr);
    }

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& stages = stages_[voice];
        float fb = feedback_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float input = readInput(inputs, 0, voice, i) - res * fb;
            float signal = input;
            for (int stage = 0; stage < 4; ++stage)
            {
                const float y = (g[stage] * signal + stages[static_cast<std::size_t>(stage)]) / (1.0f + g[stage]);
                stages[static_cast<std::size_t>(stage)] = 2.0f * y - stages[static_cast<std::size_t>(stage)];
                signal = y;
            }
            fb = std::tanh(signal);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(signal);
        }
        feedback_[voice] = fb;
    }
}

// ── physical_bar ─────────────────────────────────────────────────────────

void PhysicalBarModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void PhysicalBarModule::reset() noexcept
{
    for (auto& voice : phase_) voice.fill(0.0f);
    for (auto& voice : amp_) voice.fill(0.0f);
    prevTrig_.fill(false);
    for (std::size_t voice = 0; voice < kMaxPolyVoices; ++voice)
        rng_[voice] = 0x2545F491u + static_cast<std::uint32_t>(voice) * 0x85EBCA6Bu;
}

void PhysicalBarModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::physical_bar_tune: tune_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::physical_bar_damping: damping_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::physical_bar_decay: decay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::physical_bar_material: material_ = std::clamp(static_cast<int>(value + 0.5f), 0, 3); break;
        default: break;
    }
}

void PhysicalBarModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    static constexpr float kRatios[4][kModes] = {
        {1.0f, 2.76f, 5.40f, 8.93f},
        {1.0f, 3.90f, 8.20f, 13.30f},
        {1.0f, 2.30f, 4.50f, 7.10f},
        {1.0f, 4.20f, 9.60f, 16.10f},
    };
    const float sr = static_cast<float>(sampleRate_ > 1000.0 ? sampleRate_ : 48000.0);
    const float materialIndex = static_cast<float>(material_);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float vOct = readInput(inputs, 1, voice, 0);
        const float dampCv = readInput(inputs, 2, voice, 0);
        const float damping = std::clamp(damping_ + dampCv, 0.0f, 1.0f);
        const float note = 60.0f + tune_ + vOct * 12.0f;
        const float baseHz = noteToHz(note, 40.0f, 4000.0f);

        float coefficients[kModes] = {0.0f, 0.0f, 0.0f, 0.0f};
        for (std::size_t mode = 0; mode < kModes; ++mode)
        {
            const std::size_t row = static_cast<std::size_t>(std::min(3.0f, materialIndex));
            const float tau = (0.06f + 2.4f * decay_) / (1.0f + damping * 4.0f) / (1.0f + kRatios[row][mode] * 0.25f);
            coefficients[mode] = decayCoefficient(tau, sampleRate_);
        }

        auto& phases = phase_[voice];
        auto& amps = amp_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool trigNow = isHigh(readInput(inputs, 0, voice, i));
            if (trigNow && !prevTrig_[voice])
            {
                const std::size_t row = static_cast<std::size_t>(std::min(3.0f, materialIndex));
                for (std::size_t mode = 0; mode < kModes; ++mode)
                {
                    phases[mode] = 0.0f;
                    const float sign = nextBipolar(rng_[voice]) < 0.0f ? -1.0f : 1.0f;
                    amps[mode] = sign * 0.9f / (1.0f + kRatios[row][mode]);
                }
            }
            prevTrig_[voice] = trigNow;

            const std::size_t row = static_cast<std::size_t>(std::min(3.0f, materialIndex));
            float sum = 0.0f;
            for (std::size_t mode = 0; mode < kModes; ++mode)
            {
                sum += std::sin(kTwoPi * phases[mode]) * amps[mode];
                phases[mode] += baseHz * kRatios[row][mode] / sr;
                if (phases[mode] >= 1.0f) phases[mode] -= 1.0f;
                amps[mode] *= coefficients[mode];
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(sum * 0.7f);
        }
    }
}

// ── ana_kick ─────────────────────────────────────────────────────────────

void AnaKickModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void AnaKickModule::reset() noexcept
{
    phase_.fill(0.0f);
    amp_.fill(0.0f);
    pitchEnv_.fill(0.0f);
    prevTrig_.fill(false);
}

void AnaKickModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::ana_kick_tune: tune_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::ana_kick_decay: decay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ana_kick_punch: punch_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ana_kick_drive: drive_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ana_kick_sat: sat_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void AnaKickModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    const float sr = static_cast<float>(sampleRate_ > 1000.0 ? sampleRate_ : 48000.0);
    const float ampCoef = decayCoefficient(0.06f + 1.1f * decay_, sampleRate_);
    const float pitchCoef = decayCoefficient(0.012f + 0.09f * (1.0f - punch_), sampleRate_);
    const float driveGain = 1.0f + 6.0f * drive_;
    const float cubic = sat_ * 0.66f;
    const float levelComp = 0.85f - 0.28f * sat_;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float pitchCv = readInput(inputs, 1, voice, 0);
        float phase = phase_[voice];
        float amp = amp_[voice];
        float pitchEnv = pitchEnv_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool trigNow = isHigh(readInput(inputs, 0, voice, i));
            if (trigNow && !prevTrig_[voice])
            {
                phase = 0.0f;
                amp = 1.0f;
                pitchEnv = 1.0f;
            }
            prevTrig_[voice] = trigNow;

            const float note = 36.0f + tune_ + pitchCv * 12.0f;
            const float hz = noteToHz(note, 20.0f, 500.0f) * (1.0f + 5.0f * pitchEnv * (0.25f + 0.75f * punch_));
            const float body = std::sin(kTwoPi * phase) * amp;
            phase += std::min(hz, sr * 0.45f) / sr;
            if (phase >= 1.0f) phase -= 1.0f;

            const float driven = body * driveGain;
            const float shaped = std::clamp(driven - cubic * driven * driven * driven, -1.0f, 1.0f);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(shaped * levelComp);

            amp *= ampCoef;
            pitchEnv *= pitchCoef;
        }

        phase_[voice] = phase;
        amp_[voice] = amp;
        pitchEnv_[voice] = pitchEnv;
    }
}

} // namespace abd::axmod::dsp
