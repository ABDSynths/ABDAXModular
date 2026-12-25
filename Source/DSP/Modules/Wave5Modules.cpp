#include "Modules/Wave5Modules.h"
#include "Modules/Wave5Helpers.h"

namespace abd::axmod::dsp {
using namespace wave5_detail;

void SampleAndHoldModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void SampleAndHoldModule::reset() noexcept
{
    held_ = 0.0f;
    slewed_ = 0.0f;
    vactrol_ = 0.0f;
    prevTrig_ = false;
}

void SampleAndHoldModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::sample_and_hold_slew) slewSeconds_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::sample_and_hold_threshold) threshold_ = std::clamp(value, 0.0f, 1.0f);
}

void SampleAndHoldModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const float sr = static_cast<float>(sampleRate_);
    const float vactrolDecay = std::exp(-1.0f / (0.25f * sr));
    const float slewCoef = (slewSeconds_ > 0.0001f) ? (1.0f - std::exp(-1.0f / (slewSeconds_ * sr))) : 0.0f;

    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float in = inputs ? finiteOrZero(inputs[0].data[0][i]) : 0.0f;
        const float trig = inputs ? finiteOrZero(inputs[1].data[0][i]) : 0.0f;
        const bool trigHigh = trig > threshold_;

        if (trigHigh && !prevTrig_)
        {
            held_ = in;
            vactrol_ = 1.0f;
        }
        prevTrig_ = trigHigh;
        vactrol_ *= vactrolDecay;

        if (slewCoef > 0.0f) slewed_ += slewCoef * (held_ - slewed_);
        else slewed_ = held_;

        outputs[0].data[0][i] = clampOut(slewed_);
        outputs[1].data[0][i] = clampOut(vactrol_);
    }
}

void AnalogOverdriveModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void AnalogOverdriveModule::reset() noexcept
{
    toneState_ = 0.0f;
}

void AnalogOverdriveModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::analog_overdrive_drive: drive_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::analog_overdrive_mix: mix_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::analog_overdrive_symmetry: symmetry_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::analog_overdrive_tone: tone_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void AnalogOverdriveModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const float sr = static_cast<float>(sampleRate_);
    const float bias = (symmetry_ - 0.5f) * 0.6f;
    const float toneCoeff = onePoleCoeff(200.0f * std::exp2(tone_ * 6.5f), sr);
    const float wet = mix_;

    outputs[0].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float in = inputs ? finiteOrZero(inputs[0].data[0][i]) : 0.0f;
        const float driveCv = inputs ? finiteOrZero(inputs[1].data[0][i]) : 0.0f;
        const float drive = std::clamp(drive_ + driveCv, 0.0f, 1.0f);
        const float gain = 1.0f + drive * 28.0f;
        const float dc = std::tanh(bias * gain);
        const float shaped = std::tanh((in + bias) * gain) - dc;
        toneState_ += toneCoeff * (shaped - toneState_);
        outputs[0].data[0][i] = clampOut(in + (toneState_ - in) * wet);
    }
}

void LowPassGateModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void LowPassGateModule::reset() noexcept
{
    env_ = 0.0f;
    lp1_ = 0.0f;
    lp2_ = 0.0f;
    prevTrig_ = false;
}

void LowPassGateModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::low_pass_gate_mode: mode_ = std::clamp(static_cast<int>(std::lround(value)), 0, 2); break;
        case spec::ParamId::low_pass_gate_attack: attackSeconds_ = std::clamp(value, 0.001f, 2.0f); break;
        case spec::ParamId::low_pass_gate_release: releaseSeconds_ = std::clamp(value, 0.001f, 4.0f); break;
        case spec::ParamId::low_pass_gate_resonance: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::low_pass_gate_ping: ping_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void LowPassGateModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const float sr = static_cast<float>(sampleRate_);
    const float attackCoef = 1.0f - std::exp(-1.0f / (attackSeconds_ * sr));
    const float releaseCoef = std::exp(-1.0f / (releaseSeconds_ * sr));
    const float feedback = resonance_ * 0.85f;

    outputs[0].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float in = inputs ? finiteOrZero(inputs[0].data[0][i]) : 0.0f;
        const float gate = inputs ? finiteOrZero(inputs[1].data[0][i]) : 0.0f;
        const float trig = inputs ? finiteOrZero(inputs[2].data[0][i]) : 0.0f;
        const bool trigHigh = trig > 0.5f;

        if (trigHigh && !prevTrig_) env_ = std::max(env_, 0.25f + 0.75f * ping_);
        prevTrig_ = trigHigh;

        if (gate > 0.5f) env_ += (1.0f - env_) * attackCoef;
        else env_ *= releaseCoef;
        env_ = std::clamp(env_, 0.0f, 1.0f);

        const float cutoff = 70.0f + 11000.0f * env_ * env_;
        const float coeff = std::clamp(onePoleCoeff(cutoff, sr), 0.0005f, 0.98f);
        const float driven = std::clamp(in - lp2_ * feedback, -2.0f, 2.0f);
        lp1_ = std::clamp(lp1_ + coeff * (driven - lp1_), -2.0f, 2.0f);
        lp2_ = std::clamp(lp2_ + coeff * (lp1_ - lp2_), -2.0f, 2.0f);

        float out = lp2_;
        if (mode_ == 0) out = in * env_;
        else if (mode_ == 2) out = lp2_ * env_;
        outputs[0].data[0][i] = clampOut(out);
    }
}

} // namespace abd::axmod::dsp
