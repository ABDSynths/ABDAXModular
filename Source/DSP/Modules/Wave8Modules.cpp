#include "Modules/Wave8Modules.h"
#include "Modules/Wave8Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave8_detail;

void RingModModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void RingModModule::reset() noexcept
{
    phase_ = 0.0f;
    lfoPhase_ = 0.0f;
}

void RingModModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::ring_mod_freq_norm: freqNorm_ = v; break;
        case spec::ParamId::ring_mod_lfo_rate: lfoRate_ = v; break;
        case spec::ParamId::ring_mod_lfo_depth: lfoDepth_ = v; break;
        case spec::ParamId::ring_mod_waveform: waveform_ = v; break;
        case spec::ParamId::ring_mod_drive: drive_ = v; break;
        case spec::ParamId::ring_mod_threshold: threshold_ = v; break;
        case spec::ParamId::ring_mod_mix: mix_ = v; break;
        default: break;
    }
}

void RingModModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    const float sr = static_cast<float>(sampleRate_);
    const float baseHz = 20.0f * std::pow(400.0f, freqNorm_);
    const float lfoHz = 0.1f + 9.9f * lfoRate_;
    const float gain = 1.0f + drive_ * 7.0f;
    const float thresholdOffset = std::tanh(threshold_ * 0.5f);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
        const float mixCv = inputs ? sanitize(inputs[2].data[0][i]) : 0.0f;
        const float mix = std::clamp(mix_ + mixCv, 0.0f, 1.0f);

        const float modulator = [this]() noexcept
        {
            if (waveform_ < 0.33f) return std::sin(phase_);
            const float normalised = phase_ / kTwoPi;
            if (waveform_ < 0.66f) return normalised * 2.0f - 1.0f;
            return normalised < 0.5f ? 1.0f : -1.0f;
        }();

        const float wetL = std::tanh(inL * modulator * gain + threshold_ * 0.5f) - thresholdOffset;
        const float wetR = std::tanh(inR * modulator * gain + threshold_ * 0.5f) - thresholdOffset;

        outputs[0].data[0][i] = sanitize(inL * (1.0f - mix) + wetL * mix);
        outputs[1].data[0][i] = sanitize(inR * (1.0f - mix) + wetR * mix);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];

        const float hz = baseHz * std::max(0.0f, 1.0f + lfoDepth_ * std::sin(lfoPhase_));
        phase_ += kTwoPi * hz / sr;
        if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        lfoPhase_ += kTwoPi * lfoHz / sr;
        if (lfoPhase_ >= kTwoPi) lfoPhase_ -= kTwoPi;
    }
}

void WaveShaperModule::reset() noexcept
{
    toneL_ = 0.0f;
    toneR_ = 0.0f;
}

void WaveShaperModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::wave_shaper_shape: shape_ = v; break;
        case spec::ParamId::wave_shaper_symmetry: symmetry_ = v; break;
        case spec::ParamId::wave_shaper_gain: gain_ = v; break;
        case spec::ParamId::wave_shaper_tone: tone_ = v; break;
        case spec::ParamId::wave_shaper_mix: mix_ = v; break;
        default: break;
    }
}

float WaveShaperModule::transfer(float x) const noexcept
{
    const float g = 1.0f + gain_ * 12.0f;
    const float y = x * g;

    const float softClip = std::tanh(y);
    const float fold = 2.0f * std::abs(2.0f * (y * 0.5f - std::floor(y * 0.5f + 0.5f))) - 1.0f;
    const float sineBased = std::sin(y * 1.5707963267948966f);

    float result = 0.0f;
    if (shape_ < 0.33f)
    {
        const float t = shape_ / 0.33f;
        result = softClip * (1.0f - t) + fold * t;
    }
    else if (shape_ < 0.66f)
    {
        const float t = (shape_ - 0.33f) / 0.33f;
        result = fold * (1.0f - t) + sineBased * t;
    }
    else
    {
        result = sineBased;
    }

    const float sym = symmetry_ * 2.0f - 1.0f;
    if (sym > 0.0f)
        result += sym * result * result;
    else
        result -= (-sym) * result * result * result;

    return result / (1.0f + gain_ * 0.5f);
}

void WaveShaperModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    const float toneCoeff = 0.05f + tone_ * 0.85f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;

        const float wetL = transfer(inL);
        const float wetR = transfer(inR);
        toneL_ += toneCoeff * (wetL - toneL_);
        toneR_ += toneCoeff * (wetR - toneR_);

        outputs[0].data[0][i] = sanitize(inL * (1.0f - mix_) + toneL_ * mix_);
        outputs[1].data[0][i] = sanitize(inR * (1.0f - mix_) + toneR_ * mix_);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

void WavefolderModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    core_.prepare(static_cast<float>(sampleRate_));
    core_.setDrive(drive_);
    updateTone();
    reset();
}

void WavefolderModule::reset() noexcept
{
    core_.reset();
    lowpass_ = 0.0f;
}

void WavefolderModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::wavefolder_drive:
            drive_ = v;
            core_.setDrive(drive_);
            break;
        case spec::ParamId::wavefolder_symmetry: symmetry_ = v; break;
        case spec::ParamId::wavefolder_tone:
            tone_ = v;
            updateTone();
            break;
        case spec::ParamId::wavefolder_tune: tune_ = v; break;
        default: break;
    }
}

void WavefolderModule::updateTone() noexcept
{
    const float cutoff = 200.0f * std::pow(40.0f, tone_);
    const float exponent = -kTwoPi * cutoff / static_cast<float>(sampleRate_);
    toneCoeff_ = std::clamp(1.0f - std::exp(exponent), 0.0001f, 1.0f);
}

void WavefolderModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;

    const float asymmetry = (symmetry_ - 0.5f) * 0.8f;
    const float tuning = (tune_ - 0.5f) * 0.5f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float in = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float cv = inputs ? std::clamp(sanitize(inputs[1].data[0][i]), -4.0f, 4.0f) : 0.0f;
        const float folded = core_.processSample(in + asymmetry + tuning + cv * 0.5f);
        lowpass_ += toneCoeff_ * (folded - lowpass_);
        outputs[0].data[0][i] = sanitize(lowpass_);
    }
}

} // namespace abd::axmod::dsp
