#include "Modules/Wave1Modules.h"
#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

void AudioInModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    gainSmoother_.reset(sampleRate, 0.005);
    gainSmoother_.setCurrentAndTargetValue(gain_);
}

void AudioInModule::reset() noexcept { gainSmoother_.setCurrentAndTargetValue(gain_); }

void AudioInModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::audio_in_gain)
    {
        gain_ = std::clamp(value, 0.0f, 2.0f);
        gainSmoother_.setTargetValue(gain_);
    }
}

void AudioInModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float g = gainSmoother_.getNextValue();
        outputs[0].data[0][i] = inputs ? PortBus::sanitizeSample(inputs[0].data[0][i]) * g : 0.0f;
        outputs[1].data[0][i] = inputs ? PortBus::sanitizeSample(inputs[1].data[0][i]) * g : 0.0f;
    }
}

void AudioOutModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    levelSmoother_.reset(sampleRate, 0.005);
    levelSmoother_.setCurrentAndTargetValue(level_);
}

void AudioOutModule::reset() noexcept { levelSmoother_.setCurrentAndTargetValue(level_); }

void AudioOutModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::audio_out_level)
    {
        level_ = std::clamp(value, 0.0f, 1.0f);
        levelSmoother_.setTargetValue(level_);
    }
    else if (param == spec::ParamId::audio_out_pan)
    {
        pan_ = std::clamp(value, -1.0f, 1.0f);
    }
}

void AudioOutModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    const float mixScale = 1.0f / std::sqrt(static_cast<float>(channels));
    const float panL = std::clamp(1.0f - std::max(0.0f, pan_), 0.0f, 1.0f);
    const float panR = std::clamp(1.0f + std::min(0.0f, pan_), 0.0f, 1.0f);
    setOutputChannels(outputs, 2, 1);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float lvl = levelSmoother_.getNextValue();
        float inL = 0.0f;
        float inR = 0.0f;
        for (std::uint32_t channel = 0; channel < channels; ++channel)
        {
            inL += inputs ? readVoiceSample(inputs[0], channel, i) : 0.0f;
            inR += inputs ? readVoiceSample(inputs[1], channel, i) : 0.0f;
        }
        outputs[0].data[0][i] = inL * mixScale * lvl * panL;
        outputs[1].data[0][i] = inR * mixScale * lvl * panR;
    }
}

void AudioIn8Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    gainSmoother_.reset(sampleRate, 0.005);
    gainSmoother_.setCurrentAndTargetValue(gain_);
}

void AudioIn8Module::reset() noexcept { gainSmoother_.setCurrentAndTargetValue(gain_); }

void AudioIn8Module::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::audio_in_8_gain)
    {
        gain_ = std::clamp(value, 0.0f, 2.0f);
        gainSmoother_.setTargetValue(gain_);
    }
}

void AudioIn8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    setOutputChannels(outputs, 8, 1);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float g = gainSmoother_.getNextValue();
        for (std::uint32_t ch = 0; ch < 8; ++ch)
        {
            outputs[ch].data[0][i] = inputs ? PortBus::sanitizeSample(inputs[ch].data[0][i]) * g : 0.0f;
        }
    }
}

void AudioOut8Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    levelSmoother_.reset(sampleRate, 0.005);
    levelSmoother_.setCurrentAndTargetValue(level_);
}

void AudioOut8Module::reset() noexcept { levelSmoother_.setCurrentAndTargetValue(level_); }

void AudioOut8Module::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::audio_out_8_level)
    {
        level_ = std::clamp(value, 0.0f, 1.0f);
        levelSmoother_.setTargetValue(level_);
    }
    else if (param == spec::ParamId::audio_out_8_limiter)
    {
        limiter_ = value >= 0.5f;
    }
}

void AudioOut8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 8);
    const float mixScale = 1.0f / std::sqrt(static_cast<float>(channels));
    setOutputChannels(outputs, 8, 1);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float lvl = levelSmoother_.getNextValue();
        for (std::uint32_t port = 0; port < 8; ++port)
        {
            float sum = 0.0f;
            for (std::uint32_t channel = 0; channel < channels; ++channel)
            {
                sum += inputs ? readVoiceSample(inputs[port], channel, i) : 0.0f;
            }
            const float scaled = sum * mixScale * lvl;
            outputs[port].data[0][i] = limiter_ ? std::tanh(scaled) : scaled;
        }
    }
}

} // namespace abd::axmod::dsp
