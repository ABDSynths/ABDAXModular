#include "Modules/Wave14Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <array>
#include <cmath>
#include "Modules/Wave14Helpers.h"

namespace abd::axmod::dsp {
using namespace wave14modules_detail;

void VoxOscModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (auto& osc : oscs_)
    {
        osc.prepare(sampleRate);
        osc.setVowel(vowel_);
        osc.setFormantShift(formant_);
    }
    reset();
}

void VoxOscModule::reset() noexcept
{
    for (auto& osc : oscs_)
        osc.reset();
}

void VoxOscModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::vox_osc_vowel:
            vowel_ = clamp01(value);
            for (auto& osc : oscs_) osc.setVowel(vowel_);
            break;
        case spec::ParamId::vox_osc_formant:
            formant_ = clamp01(value);
            for (auto& osc : oscs_) osc.setFormantShift(formant_);
            break;
        case spec::ParamId::vox_osc_fine:
            fine_ = std::clamp(value, -100.0f, 100.0f);
            break;
        default:
            break;
    }
}

void VoxOscModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    outputs[0].activeChannels = channels;
    PortBus silence{};
    const PortBus* in = (inputs != nullptr) ? inputs : &silence;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& osc = oscs_[voice];
        float* out = outputs[0].data[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitch = readVoiceSample(in[0], voice, i);
            const float vowelCv = readVoiceSample(in[1], voice, i);
            const float formantCv = readVoiceSample(in[2], voice, i);
            osc.setFrequency(noteToHz(pitch, 0.0f, fine_));
            osc.setVowel(clamp01(vowel_ + vowelCv));
            osc.setFormantShift(clamp01(formant_ + formantCv));
            out[i] = osc.processSample();
        }
    }
}

// ------------------------------------------------------------------ DWGS ---

void DwgsOscModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (auto& osc : oscs_)
    {
        osc.prepare(sampleRate);
        osc.setWaveIndex(wave_);
    }
    reset();
}

void DwgsOscModule::reset() noexcept
{
    for (auto& osc : oscs_)
        osc.reset();
}

void DwgsOscModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::dwgs_osc_wave:
            wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 63);
            for (auto& osc : oscs_) osc.setWaveIndex(wave_);
            break;
        case spec::ParamId::dwgs_osc_coarse:
            coarse_ = std::clamp(value, -24.0f, 24.0f);
            break;
        case spec::ParamId::dwgs_osc_fine:
            fine_ = std::clamp(value, -100.0f, 100.0f);
            break;
        default:
            break;
    }
}

void DwgsOscModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    PortBus silence{};
    const PortBus* in = (inputs != nullptr) ? inputs : &silence;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& osc = oscs_[voice];
        float* out = outputs[0].data[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitch = readVoiceSample(in[0], voice, i);
            const float waveCv = readVoiceSample(in[1], voice, i);
            osc.setFrequency(noteToHz(pitch, coarse_, fine_));
            const int wave = std::clamp(
                wave_ + static_cast<int>(std::lround(waveCv * 63.0f)), 0, 63);
            osc.setWaveIndex(wave);
            out[i] = osc.processSample();
        }
    }
}

// ---------------------------------------------------------------- CZ env ---

void CzEnv8Module::applyStage(int index) noexcept
{
    for (auto& env : envs_)
        env.setStage(index, rates_[static_cast<std::size_t>(index)], levels_[static_cast<std::size_t>(index)]);
}

} // namespace abd::axmod::dsp
