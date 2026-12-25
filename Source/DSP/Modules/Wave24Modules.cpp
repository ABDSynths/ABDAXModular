#include "Modules/Wave24Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave24Helpers.h"

namespace abd::axmod::dsp {
using namespace wave24modules_detail;

void ConstCvModule::prepare(double, std::uint32_t) noexcept { reset(); }

void ConstCvModule::reset() noexcept { value_ = 0.0f; mode_ = 0; }

void ConstCvModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::const_cv_value: value_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::const_cv_mode: mode_ = value >= 0.5f ? 1 : 0; break;
        default: break;
    }
}

void ConstCvModule::process(const ProcessContext& ctx, const PortBus*, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 1, 1);
    const float out = mode_ == 0 ? value_ : (value_ + 1.0f) * 0.5f;
    for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[0][i] = out;
}

// ── drum_synth ───────────────────────────────────────────────────────────

void DrumSynthModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void DrumSynthModule::reset() noexcept
{
    memPhase_.fill(0.0f);
    memEnv_.fill(0.0f);
    noiseEnv_.fill(0.0f);
    pitchEnv_.fill(0.0f);
    noiseHp_.fill(0.0f);
    noisePrev_.fill(0.0f);
    prevTrig_.fill(false);
    for (std::size_t voice = 0; voice < kMaxPolyVoices; ++voice)
        rng_[voice] = 0x1F123BB5u + static_cast<std::uint32_t>(voice) * 0x9E3779B9u;
}

void DrumSynthModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::drum_synth_m_tune: mTune_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::drum_synth_s_tune: sTune_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::drum_synth_m_decay: mDecay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::drum_synth_s_decay: sDecay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::drum_synth_mix: mix_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void DrumSynthModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    const float memCoef = decayCoefficient(0.04f + 0.85f * mDecay_, sampleRate_);
    const float noiseCoef = decayCoefficient(0.02f + 0.5f * sDecay_, sampleRate_);
    const float pitchCoef = decayCoefficient(0.05f, sampleRate_);
    const float noiseTone = std::clamp(0.45f + sTune_ / 60.0f, 0.1f, 0.95f);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float pitchCv = readInput(inputs, 2, voice, 0);
        float phase = memPhase_[voice];
        float memEnv = memEnv_[voice];
        float noiseEnv = noiseEnv_[voice];
        float pitchEnv = pitchEnv_[voice];
        float highpass = noiseHp_[voice];
        float previous = noisePrev_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool trigNow = isHigh(readInput(inputs, 0, voice, i));
            if (trigNow && !prevTrig_[voice])
            {
                const float vel = readInput(inputs, 1, voice, i);
                const float level = vel > 0.01f ? std::clamp(vel, 0.0f, 1.0f) : 1.0f;
                phase = 0.0f;
                memEnv = level;
                noiseEnv = level;
                pitchEnv = 1.0f;
            }
            prevTrig_[voice] = trigNow;

            // Membrana: seno con caída de tono rápida al golpear.
            const float note = 36.0f + mTune_ + pitchCv * 12.0f + 24.0f * pitchEnv;
            const float body = std::sin(kTwoPi * phase) * memEnv;
            phase += noteToHz(note, 25.0f, 2000.0f) / static_cast<float>(sampleRate_);
            if (phase >= 1.0f) phase -= 1.0f;

            // Ruido de caja: blanco pasado por un pasa-altos de un polo.
            const float white = nextBipolar(rng_[voice]);
            highpass = white - previous + noiseTone * highpass;
            previous = white;
            const float snare = highpass * noiseEnv * 0.6f;

            outputs[0].data[voice][i] = PortBus::sanitizeSample(
                ((1.0f - mix_) * body + mix_ * snare) * 0.9f);

            memEnv *= memCoef;
            noiseEnv *= noiseCoef;
            pitchEnv *= pitchCoef;
        }

        memPhase_[voice] = phase;
        memEnv_[voice] = memEnv;
        noiseEnv_[voice] = noiseEnv;
        pitchEnv_[voice] = pitchEnv;
        noiseHp_[voice] = highpass;
        noisePrev_[voice] = previous;
    }
}

// ── braids_macro ─────────────────────────────────────────────────────────

void BraidsMacroModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BraidsMacroModule::reset() noexcept
{
    phase_.fill(0.0f);
    fmPhase_.fill(0.0f);
    tilt_.fill(0.0f);
}

void BraidsMacroModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::braids_macro_pitch: pitch_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::braids_macro_timbre: timbre_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::braids_macro_color: color_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::braids_macro_shape: shape_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void BraidsMacroModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    const float sr = static_cast<float>(sampleRate_ > 1000.0 ? sampleRate_ : 48000.0);
    const float tiltCoef = std::clamp(1.0f - (2500.0f / sr) * kTwoPi, 0.0f, 0.995f);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const float vOct = readInput(inputs, 0, voice, 0);
        const float timbreCv = readInput(inputs, 1, voice, 0);
        const float colorCv = readInput(inputs, 2, voice, 0);
        const float timbre = std::clamp(timbre_ + timbreCv, 0.0f, 1.0f);
        const float color = std::clamp(color_ + colorCv, 0.0f, 1.0f);

        const float note = 60.0f + pitch_ + vOct * 12.0f;
        const float hz = noteToHz(note, 8.0f, sr * 0.45f);
        const float increment = hz / sr;

        float phase = phase_[voice];
        float fmPhase = fmPhase_[voice];
        float tilt = tilt_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float modulation = std::sin(kTwoPi * fmPhase) * timbre * 0.75f;
            float warped = phase + modulation * 0.5f;
            warped -= std::floor(warped);

            const float shaped = morphWave(warped, shape_);
            tilt = shaped * (1.0f - tiltCoef) + tilt * tiltCoef;
            const float mixed = tilt + (shaped - tilt) * color;

            outputs[0].data[voice][i] = PortBus::sanitizeSample(mixed * 0.8f);

            phase += increment;
            if (phase >= 1.0f) phase -= 1.0f;
            fmPhase += increment * 2.0f;
            if (fmPhase >= 1.0f) fmPhase -= 1.0f;
        }

        phase_[voice] = phase;
        fmPhase_[voice] = fmPhase;
        tilt_[voice] = tilt;
    }
}

// ── multiladder ──────────────────────────────────────────────────────────

} // namespace abd::axmod::dsp
