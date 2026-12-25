#include "Modules/Wave8Modules.h"
#include "Modules/Wave8Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave8_detail;

void ChorusModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    bufferSize_ = std::clamp(static_cast<int>(sampleRate_ * 0.05), 64, kMaxDelaySamples);
    reset();
}

void ChorusModule::reset() noexcept
{
    delayL_.fill(0.0f);
    delayR_.fill(0.0f);
    writePos_ = 0;
    phase_ = 0.0f;
}

void ChorusModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::chorus_rate_hz: rate_ = std::clamp(value, 0.0f, 10.0f); break;
        case spec::ParamId::chorus_depth: depth_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::chorus_mix: mix_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void ChorusModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    const float sr = static_cast<float>(sampleRate_);
    const float buffer = static_cast<float>(bufferSize_);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;

        const float lfo = std::sin(phase_) * 0.5f + 0.5f;
        const float delaySamples = std::clamp((0.005f + 0.025f * lfo * depth_) * sr, 1.0f, buffer - 2.0f);

        delayL_[static_cast<std::size_t>(writePos_)] = inL;
        delayR_[static_cast<std::size_t>(writePos_)] = inR;

        float readPos = static_cast<float>(writePos_) - delaySamples;
        if (readPos < 0.0f) readPos += buffer;
        const int index1 = static_cast<int>(readPos);
        const int index2 = (index1 + 1) % bufferSize_;
        const float fraction = readPos - static_cast<float>(index1);

        const float delayedL = delayL_[static_cast<std::size_t>(index1)] * (1.0f - fraction)
                             + delayL_[static_cast<std::size_t>(index2)] * fraction;
        const float delayedR = delayR_[static_cast<std::size_t>(index1)] * (1.0f - fraction)
                             + delayR_[static_cast<std::size_t>(index2)] * fraction;

        outputs[0].data[0][i] = sanitize(inL * (1.0f - mix_ * 0.5f) + delayedL * mix_ * 0.5f);
        outputs[1].data[0][i] = sanitize(inR * (1.0f - mix_ * 0.5f) + delayedR * mix_ * 0.5f);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];

        phase_ += kTwoPi * (rate_ / sr);
        if (phase_ >= kTwoPi) phase_ -= kTwoPi;
        if (++writePos_ >= bufferSize_) writePos_ = 0;
    }
}

void Phaser4Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void Phaser4Module::reset() noexcept
{
    x1L_.fill(0.0f);
    y1L_.fill(0.0f);
    x1R_.fill(0.0f);
    y1R_.fill(0.0f);
    fbL_ = 0.0f;
    fbR_ = 0.0f;
    lfoPhase_ = 0.0;
}

void Phaser4Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::phaser4_rate_hz: rate_ = std::clamp(value, 0.001f, 1000.0f); break;
        case spec::ParamId::phaser4_depth: depth_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::phaser4_feedback: feedback_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::phaser4_min_hz: minHz_ = std::clamp(value, 20.0f, 5500.0f); break;
        case spec::ParamId::phaser4_max_hz: maxHz_ = std::clamp(value, 20.0f, 5500.0f); break;
        default: break;
    }
}

void Phaser4Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    const float sr = static_cast<float>(sampleRate_);
    const float nyquistLimit = sr * 0.45f;
    const float feedback = feedback_ * 0.85f;
    const float phaseInc = rate_ / sr;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
        const float centerCv = inputs ? inputs[2].data[0][i] : 0.0f;
        const float spreadCv = inputs ? inputs[3].data[0][i] : 0.0f;
        const float centerScale = std::clamp(std::pow(2.0f, centerCv), 0.25f, 4.0f);
        const float minHz = std::min(minHz_ * centerScale, nyquistLimit);
        const float maxHz = std::max(minHz, std::min(maxHz_ * centerScale, nyquistLimit));
        const float ratio = maxHz / std::max(20.0f, minHz);
        const float depth = std::clamp(depth_ + spreadCv, 0.0f, 1.0f);

        const float lfoL = std::sin(kTwoPi * static_cast<float>(lfoPhase_));
        const float lfoR = std::sin(kTwoPi * static_cast<float>(lfoPhase_) + kPi * 0.5f);
        const float cutoffL = std::clamp(minHz * std::pow(ratio, (lfoL * 0.5f + 0.5f) * depth), 20.0f, nyquistLimit);
        const float cutoffR = std::clamp(minHz * std::pow(ratio, (lfoR * 0.5f + 0.5f) * depth), 20.0f, nyquistLimit);

        const float alphaL = (std::tan(kPi * cutoffL / sr) - 1.0f) / (std::tan(kPi * cutoffL / sr) + 1.0f);
        const float alphaR = (std::tan(kPi * cutoffR / sr) - 1.0f) / (std::tan(kPi * cutoffR / sr) + 1.0f);

        float xL = inL + fbL_ * feedback;
        float xR = inR + fbR_ * feedback;
        for (int stage = 0; stage < kStages; ++stage)
        {
            const float yL = alphaL * xL + x1L_[static_cast<std::size_t>(stage)] - alphaL * y1L_[static_cast<std::size_t>(stage)];
            x1L_[static_cast<std::size_t>(stage)] = xL;
            y1L_[static_cast<std::size_t>(stage)] = yL;
            xL = yL;

            const float yR = alphaR * xR + x1R_[static_cast<std::size_t>(stage)] - alphaR * y1R_[static_cast<std::size_t>(stage)];
            x1R_[static_cast<std::size_t>(stage)] = xR;
            y1R_[static_cast<std::size_t>(stage)] = yR;
            xR = yR;
        }
        fbL_ = xL;
        fbR_ = xR;

        outputs[0].data[0][i] = sanitize(inL * 0.5f + xL * 0.5f);
        outputs[1].data[0][i] = sanitize(inR * 0.5f + xR * 0.5f);

        lfoPhase_ += phaseInc;
        if (lfoPhase_ >= 1.0) lfoPhase_ -= 1.0;
    }
}

void ReverbFdnModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    updateDelayLengths();
    reset();
}

void ReverbFdnModule::reset() noexcept
{
    for (int d = 0; d < kNumDelays; ++d)
    {
        delays_[static_cast<std::size_t>(d)].fill(0.0f);
        delayPos_[static_cast<std::size_t>(d)] = 0;
        dampingState_[static_cast<std::size_t>(d)] = 0.0f;
    }
    for (int a = 0; a < kNumAllpasses; ++a)
    {
        apL_[static_cast<std::size_t>(a)].fill(0.0f);
        apR_[static_cast<std::size_t>(a)].fill(0.0f);
        apPos_[static_cast<std::size_t>(a)] = 0;
    }
}

void ReverbFdnModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::reverb_fdn_size:
            size_ = v;
            updateDelayLengths();
            break;
        case spec::ParamId::reverb_fdn_decay: decay_ = v; break;
        case spec::ParamId::reverb_fdn_diffusion:
            diffusion_ = v;
            updateDelayLengths();
            break;
        case spec::ParamId::reverb_fdn_damping: damping_ = v; break;
        case spec::ParamId::reverb_fdn_mix: mix_ = v; break;
        default: break;
    }
}

void ReverbFdnModule::updateDelayLengths() noexcept
{
    static constexpr int baseDelay[kNumDelays] = {1433, 1789, 2053, 2591, 3169, 3793, 4201, 4877};
    static constexpr int baseAllpass[kNumAllpasses] = {347, 613, 919, 1201};
    const float rateScale = static_cast<float>(sampleRate_ / 48000.0);
    const float delayScale = (0.3f + size_ * 0.7f) * rateScale;
    const float apScale = (0.5f + size_ * 0.5f) * rateScale;

    for (int d = 0; d < kNumDelays; ++d)
    {
        const int size = std::clamp(static_cast<int>(static_cast<float>(baseDelay[d]) * delayScale), 64, kMaxDelaySamples - 1);
        delaySize_[static_cast<std::size_t>(d)] = size;
        delayPos_[static_cast<std::size_t>(d)] %= size;
    }
    for (int a = 0; a < kNumAllpasses; ++a)
    {
        const int size = std::clamp(static_cast<int>(static_cast<float>(baseAllpass[a]) * apScale), 32, kMaxAllpassSamples - 1);
        apSize_[static_cast<std::size_t>(a)] = size;
        apPos_[static_cast<std::size_t>(a)] %= size;
    }
}

void ReverbFdnModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    const float feedback = decay_ * 0.85f;
    const float dampingCoeff = 0.1f + damping_ * 0.8f;
    const float diffusionGain = 0.5f + diffusion_ * 0.4f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
        const float input = (inL + inR) * 0.5f;

        float delayOut[kNumDelays]{};
        float sum = 0.0f;
        for (int d = 0; d < kNumDelays; ++d)
        {
            const int pos = delayPos_[static_cast<std::size_t>(d)];
            const float delayed = delays_[static_cast<std::size_t>(d)][static_cast<std::size_t>(pos)];
            dampingState_[static_cast<std::size_t>(d)] += dampingCoeff * (delayed - dampingState_[static_cast<std::size_t>(d)]);
            delayOut[d] = dampingState_[static_cast<std::size_t>(d)];
            sum += delayOut[d];
        }

        for (int d = 0; d < kNumDelays; ++d)
        {
            const std::size_t index = static_cast<std::size_t>(d);
            const float matrix = sum - 2.0f * delayOut[d];
            const float value = std::clamp(input * 0.3f + matrix * feedback, -4.0f, 4.0f);
            delays_[index][static_cast<std::size_t>(delayPos_[index])] = value;
            if (++delayPos_[index] >= delaySize_[index]) delayPos_[index] = 0;
        }

        float diffL = (delayOut[0] + delayOut[2] + delayOut[4] + delayOut[6]) * 0.25f;
        float diffR = (delayOut[1] + delayOut[3] + delayOut[5] + delayOut[7]) * 0.25f;
        for (int a = 0; a < kNumAllpasses; ++a)
        {
            const std::size_t index = static_cast<std::size_t>(a);
            const std::size_t pos = static_cast<std::size_t>(apPos_[index]);

            const float apOutL = apL_[index][pos];
            apL_[index][pos] = diffL + apOutL * diffusionGain;
            diffL = apOutL - diffusionGain * diffL;

            const float apOutR = apR_[index][pos];
            apR_[index][pos] = diffR + apOutR * diffusionGain;
            diffR = apOutR - diffusionGain * diffR;

            if (++apPos_[index] >= apSize_[index]) apPos_[index] = 0;
        }

        outputs[0].data[0][i] = sanitize(inL * (1.0f - mix_) + diffL * mix_);
        outputs[1].data[0][i] = sanitize(inR * (1.0f - mix_) + diffR * mix_);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

} // namespace abd::axmod::dsp
