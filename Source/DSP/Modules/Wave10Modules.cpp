#include "Modules/Wave10Modules.h"
#include "DspCore/DspFilterFamily.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave10Helpers.h"

namespace abd::axmod::dsp {
using namespace wave10modules_detail;

void ChorusDModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    chorus_.prepare(sampleRate);
    chorus_.setOn(true);
    chorus_.setMonoMode(false);
    chorus_.setMixNorm(mix_);
    for (int i = 0; i < 4; ++i) chorus_.setPreset(i, i == mode_ - 1);
    chorus_.reset();
}

void ChorusDModule::reset() noexcept
{
    chorus_.reset();
}

void ChorusDModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::chorus_d_mode)
    {
        mode_ = std::clamp(static_cast<int>(std::lround(value)), 1, 4);
        for (int i = 0; i < 4; ++i) chorus_.setPreset(i, i == mode_ - 1);
    }
    else if (param == spec::ParamId::chorus_d_mix)
    {
        mix_ = std::clamp(value, 0.0f, 1.0f);
        chorus_.setMixNorm(mix_);
    }
}

void ChorusDModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    chorus_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

void PitchShifterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    shifter_.prepare(sampleRate);
    shifter_.setDelay1Norm(0.0f);
    shifter_.setGain1Norm(1.0f);
    shifter_.setPan1Norm(0.5f);
    shifter_.setDelay2Norm(0.0f);
    shifter_.setGain2Norm(0.0f);
    shifter_.setPan2Norm(0.5f);
    shifter_.setMixNorm(mix_);
    shifter_.setHiCutNorm(1.0f);
    updatePitch(0.0f);
    shifter_.reset();
}

void PitchShifterModule::reset() noexcept
{
    shifter_.reset();
}

void PitchShifterModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::pitch_shifter_semitones:
            semitones_ = std::clamp(value, -12.0f, 12.0f);
            updatePitch(0.0f);
            break;
        case spec::ParamId::pitch_shifter_fine:
            fineCents_ = std::clamp(value, -50.0f, 50.0f);
            shifter_.setCent1Norm((fineCents_ + 50.0f) / 100.0f);
            break;
        case spec::ParamId::pitch_shifter_mix:
            mix_ = std::clamp(value, 0.0f, 1.0f);
            shifter_.setMixNorm(mix_);
            break;
        default:
            break;
    }
}

void PitchShifterModule::updatePitch(float cv) noexcept
{
    const float semis = std::clamp(semitones_ + cv * 12.0f, -12.0f, 12.0f);
    shifter_.setSemi1Norm((semis + 12.0f) / 24.0f);
}

void PitchShifterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    float cv = 0.0f;
    if (inputs != nullptr)
    {
        for (std::uint32_t i = 0; i < n; ++i) cv += inputs[2].data[0][i];
        if (n > 0) cv /= static_cast<float>(n);
    }
    updatePitch(std::clamp(cv, -1.0f, 1.0f));

    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    shifter_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

void SpectralDelayModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    delay_.prepare(sampleRate);
    delay_.reset();
}

void SpectralDelayModule::reset() noexcept
{
    delay_.reset();
}

void SpectralDelayModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::spectral_delay_mix: delay_.setParameter(0, v); break;
        case spec::ParamId::spectral_delay_time: delay_.setParameter(1, v); break;
        case spec::ParamId::spectral_delay_bandwidth: delay_.setParameter(2, v); break;
        case spec::ParamId::spectral_delay_feedback: delay_.setParameter(3, v); break;
        case spec::ParamId::spectral_delay_diffusion: delay_.setParameter(4, v); break;
        default: break;
    }
}

void SpectralDelayModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    std::array<float, kSubBlockSize> silence{};
    const float* inL = inputs != nullptr ? inputs[0].data[0] : silence.data();
    const float* inR = inputs != nullptr ? inputs[1].data[0] : silence.data();
    setStereoActive(outputs);
    delay_.process(inL, inR, outputs[0].data[0], outputs[1].data[0], static_cast<int>(n));
}

} // namespace abd::axmod::dsp
