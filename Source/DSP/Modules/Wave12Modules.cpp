#include "Modules/Wave12Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave12Helpers.h"

namespace abd::axmod::dsp {
using namespace wave12modules_detail;

void NoiseGateModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    gate_.prepare(sampleRate);
    gate_.setThresholdNorm(threshold_);
    gate_.setRangeNorm(range_);
    gate_.setAttackNorm(attack_);
    gate_.setReleaseNorm(release_);
    gate_.setHoldNorm(hold_);
    gate_.setPunchNorm(punch_);
    gate_.setMode(mode_);
    gate_.setPower(true);
    reset();
}

void NoiseGateModule::reset() noexcept
{
    gate_.reset();
}

void NoiseGateModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::noise_gate_threshold: threshold_ = v; gate_.setThresholdNorm(v); break;
        case spec::ParamId::noise_gate_range: range_ = v; gate_.setRangeNorm(v); break;
        case spec::ParamId::noise_gate_attack: attack_ = v; gate_.setAttackNorm(v); break;
        case spec::ParamId::noise_gate_release: release_ = v; gate_.setReleaseNorm(v); break;
        case spec::ParamId::noise_gate_hold: hold_ = v; gate_.setHoldNorm(v); break;
        case spec::ParamId::noise_gate_punch: punch_ = v; gate_.setPunchNorm(v); break;
        case spec::ParamId::noise_gate_mode: mode_ = static_cast<int>(std::lround(v)); gate_.setMode(mode_); break;
        default: break;
    }
}

void NoiseGateModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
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
    gate_.process(outL, outR, outL, outR, static_cast<int>(n));
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

void CabinetDistModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    left_.prepare(sampleRate);
    right_.prepare(sampleRate);
    reset();
}

void CabinetDistModule::reset() noexcept
{
    left_.reset();
    right_.reset();
}

void CabinetDistModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::cabinet_dist_drive: drive_ = v; break;
        case spec::ParamId::cabinet_dist_mix: mix_ = v; break;
        default: break;
    }
}

void CabinetDistModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = channelPtr(inputs, 0, 0, silence);
    const float* inR = channelPtr(inputs, 1, 0, silence);
    float* outL = outputs[0].data[0];
    float* outR = outputs[1].data[0];
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float wetL = left_.processSample(inL[i], drive_);
        const float wetR = right_.processSample(inR[i], drive_);
        outL[i] = inL[i] + (wetL - inL[i]) * mix_;
        outR[i] = inR[i] + (wetR - inR[i]) * mix_;
    }
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

void DuckingDelayModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    delay_.prepare(sampleRate);
    delay_.setMixNorm(mix_);
    delay_.setTimeNorm(time_);
    delay_.setFeedbackNorm(feedback_);
    delay_.setThresholdNorm(threshold_);
    delay_.setRatioNorm(ratio_);
    reset();
}

void DuckingDelayModule::reset() noexcept
{
    delay_.reset();
}

void DuckingDelayModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::ducking_delay_mix: mix_ = v; delay_.setMixNorm(v); break;
        case spec::ParamId::ducking_delay_time: time_ = v; delay_.setTimeNorm(v); break;
        case spec::ParamId::ducking_delay_feedback: feedback_ = v; delay_.setFeedbackNorm(v); break;
        case spec::ParamId::ducking_delay_threshold: threshold_ = v; delay_.setThresholdNorm(v); break;
        case spec::ParamId::ducking_delay_ratio: ratio_ = v; delay_.setRatioNorm(v); break;
        default: break;
    }
}

void DuckingDelayModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = channelPtr(inputs, 0, 0, silence);
    const float* inR = channelPtr(inputs, 1, 0, silence);
    delay_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

} // namespace abd::axmod::dsp
