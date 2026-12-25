#include "Modules/Wave1Modules.h"
#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

void VcaModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    gainSmoother_.reset(sampleRate, 0.005);
    gainSmoother_.setCurrentAndTargetValue(gain_);
}

void VcaModule::reset() noexcept
{
    gainSmoother_.setCurrentAndTargetValue(gain_);
}

void VcaModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::vca_gain:
            gain_ = std::clamp(value, 0.0f, 1.0f);
            gainSmoother_.setTargetValue(gain_);
            break;
        case spec::ParamId::vca_cv_amount:
            cvAmount_ = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::vca_curve:
            curve_ = (value >= 0.5f) ? 1 : 0;
            break;
        default:
            break;
    }
}

void VcaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float g = gainSmoother_.getNextValue();
        for (std::uint32_t channel = 0; channel < channels; ++channel)
        {
            const float inSig = inputs ? readVoiceSample(inputs[0], channel, i) : 0.0f;
            const float cv = inputs ? std::clamp(readVoiceSample(inputs[1], channel, i), 0.0f, 1.0f) : 1.0f;
            const float envMod = (1.0f - cvAmount_) + cvAmount_ * cv;
            const float total = std::clamp(g * envMod, 0.0f, 1.0f);
            const float curved = (curve_ == 1) ? (total * total) : total;
            outputs[0].data[channel][i] = inSig * curved;
        }
    }
}

void MixerModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (int i = 0; i < 4; ++i)
    {
        smoothers_[i].reset(sampleRate, 0.005);
        smoothers_[i].setCurrentAndTargetValue(gains_[i]);
    }
    smoothers_[4].reset(sampleRate, 0.005);
    smoothers_[4].setCurrentAndTargetValue(master_);
    const double coeff = 1.0 - (6.283185307179586 * 5.0 / std::max(1000.0, sampleRate));
    dcR_ = static_cast<float>(std::clamp(coeff, 0.9, 0.99995));
    reset();
}

void MixerModule::reset() noexcept
{
    dcXPrev_.fill(0.0f);
    dcYPrev_.fill(0.0f);
}

void MixerModule::setParam(spec::ParamId param, float value) noexcept
{
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::mixer_gain_1: gains_[0] = clamped; smoothers_[0].setTargetValue(clamped); break;
        case spec::ParamId::mixer_gain_2: gains_[1] = clamped; smoothers_[1].setTargetValue(clamped); break;
        case spec::ParamId::mixer_gain_3: gains_[2] = clamped; smoothers_[2].setTargetValue(clamped); break;
        case spec::ParamId::mixer_gain_4: gains_[3] = clamped; smoothers_[3].setTargetValue(clamped); break;
        case spec::ParamId::mixer_master: master_ = clamped; smoothers_[4].setTargetValue(clamped); break;
        case spec::ParamId::mixer_dc_coupling: dcCoupled_ = (value >= 0.5f); break;
        default: break;
    }
}

void MixerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        float channelGain[4]{};
        for (int ch = 0; ch < 4; ++ch) channelGain[ch] = smoothers_[ch].getNextValue();
        const float masterGain = smoothers_[4].getNextValue();

        for (std::uint32_t channel = 0; channel < channels; ++channel)
        {
            float sum = 0.0f;
            for (int ch = 0; ch < 4; ++ch)
            {
                const float inVal = inputs ? readVoiceSample(inputs[ch], channel, i) : 0.0f;
                sum += inVal * channelGain[ch];
            }
            float out = sum * masterGain;
            if (!dcCoupled_)
            {
                const float y = out - dcXPrev_[channel] + dcR_ * dcYPrev_[channel];
                dcXPrev_[channel] = out;
                dcYPrev_[channel] = PortBus::sanitizeSample(y);
                out = dcYPrev_[channel];
            }
            outputs[0].data[channel][i] = out;
        }
    }
}

void VuScopeModule::prepare(double, std::uint32_t) noexcept { reset(); }

void VuScopeModule::reset() noexcept
{
    writeIdx_.store(0, std::memory_order_relaxed);
    readIdx_.store(0, std::memory_order_relaxed);
    lastRms_.store(0.0f, std::memory_order_relaxed);
    clipped_.store(false, std::memory_order_relaxed);
}

void VuScopeModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::vu_scope_gain) gain_ = std::clamp(value, 0.1f, 4.0f);
}

void VuScopeModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    const float mixScale = 1.0f / std::sqrt(static_cast<float>(channels));

    float sumSq = 0.0f;
    bool hitClip = false;
    std::size_t w = writeIdx_.load(std::memory_order_relaxed);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        float mixed = 0.0f;
        for (std::uint32_t channel = 0; channel < channels; ++channel)
        {
            const float x = inputs ? readVoiceSample(inputs[0], channel, i) : 0.0f;
            outputs[0].data[channel][i] = x;
            mixed += x;
        }
        mixed *= mixScale;

        const float scaled = mixed * gain_;
        sumSq += scaled * scaled;
        if (std::abs(scaled) > 1.0f) hitClip = true;
        ring_[w & kScopeRingMask] = scaled;
        ++w;
    }

    writeIdx_.store(w, std::memory_order_release);
    if (n > 0) lastRms_.store(std::sqrt(sumSq / static_cast<float>(n)), std::memory_order_relaxed);
    clipped_.store(hitClip, std::memory_order_relaxed);
}

std::size_t VuScopeModule::readScope(float* dst, std::size_t maxSamples) noexcept
{
    if (!dst || maxSamples == 0) return 0;
    std::size_t r = readIdx_.load(std::memory_order_relaxed);
    const std::size_t w = writeIdx_.load(std::memory_order_acquire);
    if ((w - r) > kScopeRingCap) r = w - kScopeRingCap;
    const std::size_t count = std::min(maxSamples, w - r);
    for (std::size_t i = 0; i < count; ++i)
    {
        dst[i] = ring_[(r + i) & kScopeRingMask];
    }
    readIdx_.store(r + count, std::memory_order_release);
    return count;
}

} // namespace abd::axmod::dsp
