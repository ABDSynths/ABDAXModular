#include "Modules/Wave9Modules.h"
#include "Modules/Wave9Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave9_detail;

void FairCompModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? static_cast<float>(sampleRate) : 44100.0f;
    core_.prepare(sampleRate);
    core_.setTimeConstantLM(timeConstLM_);
    core_.setTimeConstantRS(timeConstRS_);
    core_.reset();
}

void FairCompModule::reset() noexcept
{
    core_.reset(); sidechainEnvelope_ = 0.0f;
}

void FairCompModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::fair_comp_input_gain_lm: core_.setInputGainLM(v); break;
        case spec::ParamId::fair_comp_threshold_lm: core_.setThresholdLM(v); break;
        case spec::ParamId::fair_comp_time_const_lm:
            timeConstLM_ = v;
            core_.setTimeConstantLM(v);
            break;
        case spec::ParamId::fair_comp_dc_bias_lm: core_.setDcBiasLM(v); break;
        case spec::ParamId::fair_comp_output_gain_lm: core_.setOutputGainLM(v); break;
        case spec::ParamId::fair_comp_input_gain_rs: core_.setInputGainRS(v); break;
        case spec::ParamId::fair_comp_threshold_rs: core_.setThresholdRS(v); break;
        case spec::ParamId::fair_comp_time_const_rs:
            timeConstRS_ = v;
            core_.setTimeConstantRS(v);
            break;
        case spec::ParamId::fair_comp_dc_bias_rs: core_.setDcBiasRS(v); break;
        case spec::ParamId::fair_comp_output_gain_rs: core_.setOutputGainRS(v); break;
        case spec::ParamId::fair_comp_bias_balance: core_.setBiasBalance(v); break;
        case spec::ParamId::fair_comp_mode:
            core_.setMode(static_cast<int>(std::lround(std::clamp(value, 0.0f, 3.0f))));
            break;
        default: break;
    }
}

void FairCompModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1; outputs[1].activeChannels = 1; outputs[2].activeChannels = 1; outputs[3].activeChannels = 1;

    const bool sidechainConnected = inputs && inputs[2].activeChannels > 0;
    float silence[kSubBlockSize] = {};
    const float* inL = inputs ? inputs[0].data[0] : silence; const float* inR = inputs ? inputs[1].data[0] : silence;
    if (!sidechainConnected)
    {
        core_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
    }
    else
    {
        const float* sc = inputs[2].data[0]; float* outL = outputs[0].data[0]; float* outR = outputs[1].data[0];
        static constexpr float kAttack[6] = {0.0002f,0.0002f,0.0004f,0.0008f,0.0002f,0.0004f};
        static constexpr float kRelease[6] = {0.3f,0.8f,2.0f,5.0f,8.0f,15.0f};
        const int tc = 1 + static_cast<int>(timeConstLM_ * 5.0f); const int tcIdx = std::clamp(tc - 1, 0, 5);
        const float attCoeff = 1.0f - std::exp(-1.0f / (kAttack[tcIdx] * sampleRate_)); const float relCoeff = 1.0f - std::exp(-1.0f / (kRelease[tcIdx] * sampleRate_));
        const float inGainDb = -20.0f + inputGainLM_ * 20.0f; const float inGain = std::pow(10.0f, inGainDb / 20.0f);
        const float thresholdDb = -40.0f + thresholdLM_ * 40.0f; const float outputGainLin = std::pow(10.0f, (-18.0f + outputGainLM_ * 24.0f) / 20.0f);
        const float ratio = 2.0f + dcBiasLM_ * 28.0f; const float kneeDb = 20.0f - dcBiasLM_ * 18.0f; const float halfKnee = kneeDb * 0.5f;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float scIn = sanitize(sc ? sc[i] : 0.0f); const float absSc = std::abs(scIn * inGain);
            if (absSc > sidechainEnvelope_) sidechainEnvelope_ += attCoeff * (absSc - sidechainEnvelope_); else sidechainEnvelope_ += relCoeff * (absSc - sidechainEnvelope_);
            const float envDb = 20.0f * std::log10(std::max(1e-5f, sidechainEnvelope_)); float gainReductionDb = 0.0f;
            if (envDb > thresholdDb - halfKnee)
            {
                if (envDb < thresholdDb + halfKnee) { const float kneeDiff = envDb - (thresholdDb - halfKnee); gainReductionDb = (1.0f - 1.0f / ratio) * kneeDiff * kneeDiff / (2.0f * kneeDb); }
                else gainReductionDb = (1.0f - 1.0f / ratio) * (envDb - thresholdDb);
            }
            const float gain = outputGainLin * std::pow(10.0f, -gainReductionDb / 20.0f); const float left = sanitize(inL ? inL[i] : 0.0f); const float right = sanitize(inR ? inR[i] : 0.0f);
            outL[i] = sanitize(left * inGain * gain); outR[i] = sanitize(right * inGain * gain); // la ganancia de entrada sigue aplicada
        }
    }
    for (std::uint32_t i = 0; i < n; ++i) { outputs[2].data[0][i] = outputs[0].data[0][i]; outputs[3].data[0][i] = outputs[1].data[0][i]; }
}

void FreqShifterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    core_.prepare(sampleRate);
}

void FreqShifterModule::reset() noexcept
{
    core_.reset();
}

void FreqShifterModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::freq_shifter_mix: core_.setMixNorm(v); break;
        case spec::ParamId::freq_shifter_shift_norm: core_.setShiftNorm(v); break;
        case spec::ParamId::freq_shifter_lfo_rate: core_.setLfoRateNorm(v); break;
        case spec::ParamId::freq_shifter_lfo_depth: core_.setLfoDepthNorm(v); break;
        case spec::ParamId::freq_shifter_feedback: core_.setFeedbackNorm(v); break;
        default: break;
    }
}

void FreqShifterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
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

void Ms2000EnsembleModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    bufferSize_ = std::clamp(static_cast<int>(sampleRate_ * 0.03) + 16, 128, kMaxDelaySamples);
    reset();
}

void Ms2000EnsembleModule::reset() noexcept
{
    delay_.fill(0.0f);
    writePos_ = 0;
    slowPhase_ = 0.0;
    fastPhase_ = 0.0;
}

void Ms2000EnsembleModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::ms2000_ensemble_speed) speed_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::ms2000_ensemble_depth) depth_ = std::clamp(value, 0.0f, 1.0f);
}

float Ms2000EnsembleModule::readDelay(float delaySamples) const noexcept
{
    float readPos = static_cast<float>(writePos_) - delaySamples;
    while (readPos < 0.0f) readPos += static_cast<float>(bufferSize_);
    const int index0 = static_cast<int>(readPos) % bufferSize_;
    const int index1 = (index0 + 1) % bufferSize_;
    const float fraction = readPos - std::floor(readPos);
    return delay_[static_cast<std::size_t>(index0)] * (1.0f - fraction)
         + delay_[static_cast<std::size_t>(index1)] * fraction;
}

void Ms2000EnsembleModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    const float sr = static_cast<float>(sampleRate_);
    const float slowRate = 0.35f + 1.25f * speed_;
    const float fastRate = 4.50f + 3.00f * speed_;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
        delay_[static_cast<std::size_t>(writePos_)] = 0.35f * (inL + inR);

        slowPhase_ += static_cast<double>(slowRate / sr);
        if (slowPhase_ >= 1.0) slowPhase_ -= std::floor(slowPhase_);
        fastPhase_ += static_cast<double>(fastRate / sr);
        if (fastPhase_ >= 1.0) fastPhase_ -= std::floor(fastPhase_);

        const float fastTri = 0.20f * triangleWave(wrap01(static_cast<float>(fastPhase_)));
        const float mod1 = triangleWave(wrap01(static_cast<float>(slowPhase_))) + fastTri;
        const float mod2 = triangleWave(wrap01(static_cast<float>(slowPhase_ + 1.0 / 3.0))) + fastTri;
        const float mod3 = triangleWave(wrap01(static_cast<float>(slowPhase_ + 2.0 / 3.0))) - fastTri;

        const float baseDelay = 0.0050f * sr;
        const float sweep = 0.0035f * sr * depth_;
        const float tap1 = readDelay(std::max(1.0f, baseDelay + mod1 * sweep));
        const float tap2 = readDelay(std::max(1.0f, baseDelay + mod2 * sweep));
        const float tap3 = readDelay(std::max(1.0f, baseDelay + mod3 * sweep));

        writePos_ = (writePos_ + 1) % bufferSize_;

        const float wetL = (0.8f * tap1 + 0.4f * tap2 + 0.2f * tap3) * depth_;
        const float wetR = (0.2f * tap1 + 0.4f * tap2 + 0.8f * tap3) * depth_;
        const float dryGain = 1.0f - 0.5f * depth_;

        outputs[0].data[0][i] = sanitize(dryGain * inL + wetL);
        outputs[1].data[0][i] = sanitize(dryGain * inR + wetR);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

} // namespace abd::axmod::dsp
