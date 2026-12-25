#include "Modules/Wave11Modules.h"
#include "Modules/Wave11Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave11_detail;

void TapeDelayModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    delay_.prepare(sampleRate);
    delay_.setMixNorm(mix_);
    delay_.setTimeNorm(time_);
    delay_.setFeedbackNorm(feedback_);
    delay_.setWobbleNorm(wobble_);
    delay_.setSaturationNorm(saturation_);
    delay_.setToneNorm(tone_);
}

void TapeDelayModule::reset() noexcept { delay_.reset(); }

void TapeDelayModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::tape_delay_mix: mix_ = v; delay_.setMixNorm(v); break;
        case spec::ParamId::tape_delay_time: time_ = v; delay_.setTimeNorm(v); break;
        case spec::ParamId::tape_delay_feedback: feedback_ = v; delay_.setFeedbackNorm(v); break;
        case spec::ParamId::tape_delay_wobble: wobble_ = v; delay_.setWobbleNorm(v); break;
        case spec::ParamId::tape_delay_saturation: saturation_ = v; delay_.setSaturationNorm(v); break;
        case spec::ParamId::tape_delay_tone: tone_ = v; delay_.setToneNorm(v); break;
        default: break;
    }
}

void TapeDelayModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    delay_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

void FlangerModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    flanger_.prepare(sampleRate);
    flanger_.setRateNorm(rate_);
    flanger_.setDepthLNorm(depthL_);
    flanger_.setDepthRNorm(depthR_);
    flanger_.setBaseDelayLNorm(baseDelay_);
    flanger_.setBaseDelayRNorm(baseDelay_);
    flanger_.setPhaseNorm(phase_);
    flanger_.setFeedbackNorm(feedback_);
}

void FlangerModule::reset() noexcept { flanger_.reset(); }

void FlangerModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::flanger_rate: rate_ = v; flanger_.setRateNorm(v); break;
        case spec::ParamId::flanger_depth_l: depthL_ = v; flanger_.setDepthLNorm(v); break;
        case spec::ParamId::flanger_depth_r: depthR_ = v; flanger_.setDepthRNorm(v); break;
        case spec::ParamId::flanger_base_delay:
            baseDelay_ = v;
            flanger_.setBaseDelayLNorm(v);
            flanger_.setBaseDelayRNorm(v);
            break;
        case spec::ParamId::flanger_phase: phase_ = v; flanger_.setPhaseNorm(v); break;
        case spec::ParamId::flanger_feedback: feedback_ = v; flanger_.setFeedbackNorm(v); break;
        default: break;
    }
}

void FlangerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    flanger_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

void RotarySpeakerModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    rotary_.prepare(sampleRate);
    rotary_.setLoSpeedNorm(loSpeed_);
    rotary_.setHiSpeedNorm(hiSpeed_);
    rotary_.setAccelNorm(accel_);
    rotary_.setDistanceNorm(distance_);
    rotary_.setBalanceNorm(balance_);
    rotary_.setMotorRunning(true);
    rotary_.setSpeedFast(fast_);
}

void RotarySpeakerModule::reset() noexcept { rotary_.reset(); }

void RotarySpeakerModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::rotary_speaker_lo_speed: loSpeed_ = v; rotary_.setLoSpeedNorm(v); break;
        case spec::ParamId::rotary_speaker_hi_speed: hiSpeed_ = v; rotary_.setHiSpeedNorm(v); break;
        case spec::ParamId::rotary_speaker_accel: accel_ = v; rotary_.setAccelNorm(v); break;
        case spec::ParamId::rotary_speaker_distance: distance_ = v; rotary_.setDistanceNorm(v); break;
        case spec::ParamId::rotary_speaker_balance: balance_ = v; rotary_.setBalanceNorm(v); break;
        case spec::ParamId::rotary_speaker_fast: fast_ = v >= 0.5f; rotary_.setSpeedFast(fast_); break;
        default: break;
    }
}

void RotarySpeakerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    rotary_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

void AutoPanModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    panner_.prepare(sampleRate);
    panner_.setSpeedNorm(speed_);
    panner_.setWaveNorm(wave_);
    panner_.setDepthNorm(depth_);
    panner_.setEnvSpdNorm(envSpeed_);
    panner_.setEnvDepthNorm(envDepth_);
    panner_.setAttackNorm(attack_);
    panner_.setReleaseNorm(release_);
    panner_.setHoldNorm(hold_);
}

void AutoPanModule::reset() noexcept { panner_.reset(); }

void AutoPanModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::auto_pan_speed: speed_ = v; panner_.setSpeedNorm(v); break;
        case spec::ParamId::auto_pan_wave: wave_ = v; panner_.setWaveNorm(v); break;
        case spec::ParamId::auto_pan_depth: depth_ = v; panner_.setDepthNorm(v); break;
        case spec::ParamId::auto_pan_env_spd: envSpeed_ = v; panner_.setEnvSpdNorm(v); break;
        case spec::ParamId::auto_pan_env_depth: envDepth_ = v; panner_.setEnvDepthNorm(v); break;
        case spec::ParamId::auto_pan_attack: attack_ = v; panner_.setAttackNorm(v); break;
        case spec::ParamId::auto_pan_release: release_ = v; panner_.setReleaseNorm(v); break;
        case spec::ParamId::auto_pan_hold: hold_ = v; panner_.setHoldNorm(v); break;
        default: break;
    }
}

void AutoPanModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    panner_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

} // namespace abd::axmod::dsp
