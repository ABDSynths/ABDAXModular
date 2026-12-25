#include "Modules/Wave14Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <array>
#include <cmath>
#include "Modules/Wave14Helpers.h"

namespace abd::axmod::dsp {
using namespace wave14modules_detail;

void CzEnv8Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (auto& env : envs_)
    {
        env.setSampleRate(sampleRate);
        env.setSustainPoint(sustainPoint_);
        env.setEndPoint(endPoint_);
        for (int i = 0; i < 8; ++i)
            env.setStage(i, rates_[static_cast<std::size_t>(i)], levels_[static_cast<std::size_t>(i)]);
        env.reset();
    }
    gateHigh_.fill(false);
}

void CzEnv8Module::reset() noexcept
{
    for (auto& env : envs_)
        env.reset();
    gateHigh_.fill(false);
}

void CzEnv8Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::cz_env8_rate1: rates_[0] = clamp01(value); applyStage(0); break;
        case spec::ParamId::cz_env8_rate2: rates_[1] = clamp01(value); applyStage(1); break;
        case spec::ParamId::cz_env8_rate3: rates_[2] = clamp01(value); applyStage(2); break;
        case spec::ParamId::cz_env8_rate4: rates_[3] = clamp01(value); applyStage(3); break;
        case spec::ParamId::cz_env8_rate5: rates_[4] = clamp01(value); applyStage(4); break;
        case spec::ParamId::cz_env8_rate6: rates_[5] = clamp01(value); applyStage(5); break;
        case spec::ParamId::cz_env8_rate7: rates_[6] = clamp01(value); applyStage(6); break;
        case spec::ParamId::cz_env8_rate8: rates_[7] = clamp01(value); applyStage(7); break;
        case spec::ParamId::cz_env8_level1: levels_[0] = clamp01(value); applyStage(0); break;
        case spec::ParamId::cz_env8_level2: levels_[1] = clamp01(value); applyStage(1); break;
        case spec::ParamId::cz_env8_level3: levels_[2] = clamp01(value); applyStage(2); break;
        case spec::ParamId::cz_env8_level4: levels_[3] = clamp01(value); applyStage(3); break;
        case spec::ParamId::cz_env8_level5: levels_[4] = clamp01(value); applyStage(4); break;
        case spec::ParamId::cz_env8_level6: levels_[5] = clamp01(value); applyStage(5); break;
        case spec::ParamId::cz_env8_level7: levels_[6] = clamp01(value); applyStage(6); break;
        case spec::ParamId::cz_env8_level8: levels_[7] = clamp01(value); applyStage(7); break;
        case spec::ParamId::cz_env8_sustain:
            sustainPoint_ = std::clamp(static_cast<int>(std::lround(value)), -1, 7);
            for (auto& env : envs_) env.setSustainPoint(sustainPoint_);
            break;
        case spec::ParamId::cz_env8_end:
            endPoint_ = std::clamp(static_cast<int>(std::lround(value)), 1, 7);
            for (auto& env : envs_) env.setEndPoint(endPoint_);
            break;
        default:
            break;
    }
}

void CzEnv8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    PortBus silence{};
    const PortBus* in = (inputs != nullptr) ? inputs : &silence;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& env = envs_[voice];
        float* out = outputs[0].data[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool gate = readVoiceSample(in[0], voice, i) > 0.5f;
            const bool retrig = readVoiceSample(in[1], voice, i) > 0.5f;
            if (gate && !gateHigh_[voice]) env.noteOn();
            else if (!gate && gateHigh_[voice]) env.noteOff();
            else if (retrig && !gateHigh_[voice]) env.noteOn();
            gateHigh_[voice] = gate;
            out[i] = env.processSample();
        }
    }
}

// ------------------------------------------------------------ Mod seq 16 ---

void ModSeq16Module::applyMode() noexcept
{
    auto& track = seq_.getTrack(0);
    track.length = length_;
    track.mode = static_cast<abd::synth::ModSeqMode>(std::clamp(mode_, 0, 3));
    track.motion = (motion_ == 0) ? abd::synth::ModSeqMotion::Step : abd::synth::ModSeqMotion::Smooth;
    track.steps = steps_;
}

void ModSeq16Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    seq_.prepare(sampleRate);
    seq_.setSyncResolution(rate_);
    seq_.setEnabled(true);
    applyMode();
    seq_.reset();
    resetHigh_ = false;
}

void ModSeq16Module::reset() noexcept
{
    seq_.triggerKeySync(0, 1);
    resetHigh_ = false;
}

void ModSeq16Module::setParam(spec::ParamId param, float value) noexcept
{
    const int step = modSeqStepIndex(param);
    if (step >= 0)
    {
        steps_[static_cast<std::size_t>(step)] = clamp01(value);
        seq_.getTrack(0).steps[static_cast<std::size_t>(step)] = steps_[static_cast<std::size_t>(step)];
        return;
    }

    switch (param)
    {
        case spec::ParamId::mod_seq_16_length:
            length_ = std::clamp(static_cast<int>(std::lround(value)), 1, 16);
            applyMode();
            break;
        case spec::ParamId::mod_seq_16_mode:
            mode_ = std::clamp(static_cast<int>(std::lround(value)), 0, 3);
            applyMode();
            break;
        case spec::ParamId::mod_seq_16_motion:
            motion_ = std::clamp(static_cast<int>(std::lround(value)), 0, 1);
            applyMode();
            break;
        case spec::ParamId::mod_seq_16_rate:
            rate_ = std::clamp(static_cast<int>(std::lround(value)), 0, 15);
            seq_.setSyncResolution(rate_);
            break;
        default:
            break;
    }
}

void ModSeq16Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    const bool resetHigh = (inputs != nullptr) && (readVoiceSample(inputs[0], 0, 0) > 0.5f);
    if (resetHigh && !resetHigh_)
        seq_.triggerKeySync(0, 1);
    resetHigh_ = resetHigh;

    seq_.setEnabled(true);
    seq_.setTempoBPM(static_cast<float>(ctx.bpm));
    seq_.advanceClock(static_cast<int>(n));

    const float cv = std::clamp(seq_.getTrackOutput(0), 0.0f, 1.0f);
    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float* out = outputs[0].data[voice];
        for (std::uint32_t i = 0; i < n; ++i)
            out[i] = cv;
    }
}

} // namespace abd::axmod::dsp
