#include "Modules/Wave12Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave12Helpers.h"

namespace abd::axmod::dsp {
using namespace wave12modules_detail;

void Env4L4tModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    for (auto& env : env_)
    {
        env.prepare(sampleRate_);
        env.setCalibration(20.0f);
    }
    applyAll();
    reset();
}

void Env4L4tModule::reset() noexcept
{
    for (auto& env : env_) env.reset();
    prevGate_.fill(0.0f);
    prevTrig_.fill(0.0f);
    lastChannels_ = 1;
}

void Env4L4tModule::applyAll() noexcept
{
    for (auto& env : env_)
        env.setParameters(levels_[0], levels_[1], levels_[2], levels_[3],
                          times_[0], times_[1], times_[2], times_[3], repeat_);
}

void Env4L4tModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::env_4l4t_level1: levels_[0] = value; break;
        case spec::ParamId::env_4l4t_level2: levels_[1] = value; break;
        case spec::ParamId::env_4l4t_level3: levels_[2] = value; break;
        case spec::ParamId::env_4l4t_level4: levels_[3] = value; break;
        case spec::ParamId::env_4l4t_time1: times_[0] = v; break;
        case spec::ParamId::env_4l4t_time2: times_[1] = v; break;
        case spec::ParamId::env_4l4t_time3: times_[2] = v; break;
        case spec::ParamId::env_4l4t_time4: times_[3] = v; break;
        case spec::ParamId::env_4l4t_repeat: repeat_ = v >= 0.5f; break;
        default: break;
    }
    applyAll();
}

void Env4L4tModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    if (channels < lastChannels_)
    {
        for (std::uint32_t v = channels; v < lastChannels_; ++v)
        {
            env_[v].reset();
            prevGate_[v] = 0.0f;
            prevTrig_[v] = 0.0f;
        }
    }
    lastChannels_ = channels;

    for (std::uint32_t channel = 0; channel < channels; ++channel)
    {
        auto& env = env_[channel];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = inputs != nullptr ? PortBus::sanitizeSample(inputs[0].data[channel][i]) : 0.0f;
            const float trig = inputs != nullptr ? PortBus::sanitizeSample(inputs[1].data[channel][i]) : 0.0f;
            const bool gateHigh = gate > 0.5f;
            const bool trigHigh = trig > 0.5f;
            if (trigHigh && prevTrig_[channel] <= 0.5f)
                env.trigger();
            else if (gateHigh && prevGate_[channel] <= 0.5f)
                env.trigger();
            if (!gateHigh && prevGate_[channel] > 0.5f)
                env.release();
            prevGate_[channel] = gate;
            prevTrig_[channel] = trig;
            outputs[0].data[channel][i] = PortBus::sanitizeSample(env.process());
        }
    }
}

void MasterLimiterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    limiter_.prepare(sampleRate);
    limiter_.setCeilingDb(-12.0f + ceiling_ * 12.0f);
    limiter_.setReleaseMs(5.0f + release_ * 495.0f);
    limiter_.setEnabled(enabled_);
    reset();
}

void MasterLimiterModule::reset() noexcept
{
    limiter_.reset();
}

void MasterLimiterModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::master_limiter_ceiling:
            ceiling_ = v;
            limiter_.setCeilingDb(-12.0f + v * 12.0f);
            break;
        case spec::ParamId::master_limiter_release:
            release_ = v;
            limiter_.setReleaseMs(5.0f + v * 495.0f);
            break;
        case spec::ParamId::master_limiter_enabled:
            enabled_ = v >= 0.5f;
            limiter_.setEnabled(enabled_);
            break;
        default: break;
    }
}

void MasterLimiterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    float* outL = outputs[0].data[0];
    float* outR = outputs[1].data[0];
    const float* inL = channelPtr(inputs, 0, 0, silence);
    const float* inR = channelPtr(inputs, 1, 0, silence);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        outL[i] = inL[i];
        outR[i] = inR[i];
    }
    limiter_.process(outL, outR, static_cast<int>(n));
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

} // namespace abd::axmod::dsp
