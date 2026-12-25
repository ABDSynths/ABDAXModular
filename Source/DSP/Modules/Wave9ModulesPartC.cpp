#include "Modules/Wave9Modules.h"
#include "Modules/Wave9Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave9_detail;

void ShimmerDelayModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    core_.prepare(sampleRate);
}

void ShimmerDelayModule::reset() noexcept
{
    core_.reset();
}

void ShimmerDelayModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::shimmer_delay_mix: core_.setParameter(0, v); break;
        case spec::ParamId::shimmer_delay_time_norm: core_.setParameter(1, v); break;
        case spec::ParamId::shimmer_delay_feedback: core_.setParameter(2, v); break;
        case spec::ParamId::shimmer_delay_pitch_norm: core_.setParameter(3, v); break;
        case spec::ParamId::shimmer_delay_reverb_mix: core_.setParameter(4, v); break;
        default: break;
    }
}

void ShimmerDelayModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    core_.process(inputs ? inputs[0].data[0] : nullptr,
                  inputs ? inputs[1].data[0] : nullptr,
                  outputs[0].data[0],
                  outputs[1].data[0],
                  static_cast<int>(n));
    for (std::uint32_t i = 0; i < n; ++i)
    {
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

void SolinaEnsembleModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    core_.prepare(sampleRate);
}

void SolinaEnsembleModule::reset() noexcept
{
    core_.reset();
}

void SolinaEnsembleModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::solina_ensemble_rate: core_.setRateNorm(value); break;
        case spec::ParamId::solina_ensemble_depth: core_.setDepthNorm(value); break;
        case spec::ParamId::solina_ensemble_feedback: core_.setFeedbackNorm(value); break;
        case spec::ParamId::solina_ensemble_spread: core_.setSpreadNorm(value); break;
        case spec::ParamId::solina_ensemble_mix: core_.setMixNorm(value); break;
        case spec::ParamId::solina_ensemble_mode:
            core_.setMode(value >= 0.5f ? abd::dsp::DspSolinaEnsemble::Mode::DualLFO
                                        : abd::dsp::DspSolinaEnsemble::Mode::Standard);
            break;
        default: break;
    }
}

void SolinaEnsembleModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        float left = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        float right = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
        core_.processSample(left, right);
        outputs[0].data[0][i] = sanitize(left);
        outputs[1].data[0][i] = sanitize(right);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

void VocoderModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    core_.prepare(sampleRate);
    core_.setAttackRelease(attackSec_, releaseSec_);
    core_.setLogFrequencies(minHz_, maxHz_);
}

void VocoderModule::reset() noexcept
{
    core_.reset();
}

void VocoderModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::vocoder_band_count:
            core_.setBandCount(static_cast<int>(std::lround(std::clamp(value, 4.0f, 32.0f))));
            break;
        case spec::ParamId::vocoder_formant_shift:
            core_.setFormantShiftNorm(std::clamp(value, 0.0f, 1.0f));
            break;
        case spec::ParamId::vocoder_attack_sec:
            attackSec_ = std::clamp(value, 0.001f, 1.0f);
            core_.setAttackRelease(attackSec_, releaseSec_);
            break;
        case spec::ParamId::vocoder_release_sec:
            releaseSec_ = std::clamp(value, 0.001f, 1.0f);
            core_.setAttackRelease(attackSec_, releaseSec_);
            break;
        case spec::ParamId::vocoder_min_hz:
            minHz_ = std::clamp(value, 50.0f, 2000.0f);
            core_.setLogFrequencies(minHz_, maxHz_);
            break;
        case spec::ParamId::vocoder_max_hz:
            maxHz_ = std::clamp(value, 2000.0f, 15000.0f);
            core_.setLogFrequencies(minHz_, maxHz_);
            break;
        case spec::ParamId::vocoder_use_internal:
            core_.setUseInternalModulator(value >= 0.5f);
            break;
        default: break;
    }
}

void VocoderModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    float silence[kSubBlockSize]{};
    const float* carrierL = inputs ? inputs[0].data[0] : silence;
    const float* carrierR = inputs ? inputs[1].data[0] : silence;
    const float* modL = inputs ? inputs[2].data[0] : silence;
    const float* modR = inputs ? inputs[3].data[0] : silence;

    core_.process(carrierL, carrierR, modL, modR,
                  outputs[0].data[0], outputs[1].data[0],
                  static_cast<int>(n));
}

void DriftHubModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    const double exponent = -1.0 / (0.05 * sampleRate_);
    slewCoeff_ = std::clamp(static_cast<float>(1.0 - std::exp(exponent)), 0.0001f, 1.0f);
    reset();
}

void DriftHubModule::reset() noexcept
{
    static constexpr float offsets[kOutputs] = {0.0f, 0.13f, 0.27f, 0.41f, 0.58f};
    rngState_ = 1u;
    for (int i = 0; i < kOutputs; ++i)
    {
        phase_[static_cast<std::size_t>(i)] = offsets[i];
        target_[static_cast<std::size_t>(i)] = 0.0f;
        value_[static_cast<std::size_t>(i)] = 0.0f;
    }
}

void DriftHubModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::drift_hub_voice_drift) voiceDrift_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::drift_hub_param_drift) paramDrift_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::drift_hub_drift_rate) driftRate_ = std::clamp(value, 0.0f, 1.0f);
}

float DriftHubModule::nextRandom() noexcept
{
    rngState_ = rngState_ * 1664525u + 1013904223u;
    return -1.0f + 2.0f * (static_cast<float>(rngState_ & 0x7FFFFFFFu) / 2147483647.0f);
}

void DriftHubModule::process(const ProcessContext& ctx, const PortBus*, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    for (int out = 0; out < kOutputs; ++out)
        outputs[out].activeChannels = 1;

    const float controlHz = 0.01f + driftRate_ * 9.99f;
    const float phaseInc = controlHz / static_cast<float>(sampleRate_);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        for (int out = 0; out < kOutputs; ++out)
        {
            const std::size_t index = static_cast<std::size_t>(out);
            phase_[index] += phaseInc;
            if (phase_[index] >= 1.0f)
            {
                phase_[index] -= 1.0f;
                target_[index] = nextRandom();
            }
            value_[index] += slewCoeff_ * (target_[index] - value_[index]);
        }

        outputs[0].data[0][i] = sanitize(value_[0] * voiceDrift_ * 0.5f);
        outputs[1].data[0][i] = sanitize(value_[1] * voiceDrift_ * 0.5f);
        outputs[2].data[0][i] = sanitize(value_[2] * paramDrift_ * 0.2f);
        outputs[3].data[0][i] = sanitize(value_[3] * paramDrift_ * 0.2f);
        outputs[4].data[0][i] = sanitize(value_[4] * paramDrift_ * 0.2f);
    }
}

} // namespace abd::axmod::dsp
