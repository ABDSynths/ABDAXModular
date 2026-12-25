#include "Modules/Wave20KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave20Helpers.h"

namespace abd::axmod::dsp {
using namespace wave20ksolotimodules_detail;

void EnvLine2Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void EnvLine2Module::reset() noexcept
{
    stage_.fill(Stage::idle);
    value_.fill(0.0f);
    progress_.fill(0.0f);
    prevTrig_.fill(0.0f);
}

void EnvLine2Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::env_line2_level0: level0_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::env_line2_level1: level1_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::env_line2_level2: level2_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::env_line2_time_a: timeA_ = std::clamp(value, 0.001f, 5.0f); break;
        case spec::ParamId::env_line2_time_b: timeB_ = std::clamp(value, 0.001f, 5.0f); break;
        default: break;
    }
}

void EnvLine2Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;
    outputs[1].activeChannels = channels;

    const float stepA = static_cast<float>(1.0 / (std::max(0.001f, timeA_) * sampleRate_));
    const float stepB = static_cast<float>(1.0 / (std::max(0.001f, timeB_) * sampleRate_));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        Stage stage = stage_[voice];
        float value = value_[voice];
        float progress = progress_[voice];
        float prevTrig = prevTrig_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trig = readInput(inputs, 0, voice, i);
            if (isHigh(trig) && !isHigh(prevTrig))
            {
                stage = Stage::segmentA;
                progress = 0.0f;
                value = level0_;
            }
            prevTrig = trig;

            switch (stage)
            {
                case Stage::segmentA:
                    progress += stepA;
                    if (progress >= 1.0f)
                    {
                        progress = 0.0f;
                        value = level1_;
                        stage = Stage::segmentB;
                    }
                    else
                    {
                        value = level0_ + (level1_ - level0_) * progress;
                    }
                    break;
                case Stage::segmentB:
                    progress += stepB;
                    if (progress >= 1.0f)
                    {
                        progress = 1.0f;
                        value = level2_;
                        stage = Stage::hold;
                    }
                    else
                    {
                        value = level1_ + (level2_ - level1_) * progress;
                    }
                    break;
                case Stage::hold:
                case Stage::idle:
                default:
                    value = level2_;
                    break;
            }

            outputs[0].data[voice][i] = PortBus::sanitizeSample(value);
            // La fase recorre los dos tramos y se queda arriba al terminar.
            const float phase = (stage == Stage::segmentA) ? progress * 0.5f
                              : (stage == Stage::segmentB) ? 0.5f + progress * 0.5f
                                                           : 1.0f;
            outputs[1].data[voice][i] = PortBus::sanitizeSample(phase);
        }

        stage_[voice] = stage;
        value_[voice] = value;
        progress_[voice] = progress;
        prevTrig_[voice] = prevTrig;
    }
}

// ---------------------------------------------------------------- Super square ---

void SuperSquareModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SuperSquareModule::reset() noexcept
{
    for (auto& voice : phase_) voice.fill(0.0);
}

void SuperSquareModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::supersquare_pitch)
        semitones_ = std::clamp(value, -24.0f, 24.0f);
}

void SuperSquareModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    // Siete cuadradas repartidas en una franja estrecha de desafinacion.
    constexpr double kDetune[7] = {-0.12, -0.08, -0.04, 0.0, 0.04, 0.08, 0.12};

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(semitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            double sum = 0.0;
            for (std::uint32_t osc = 0; osc < 7; ++osc)
            {
                const double increment = std::clamp(hzFromNote(note + kDetune[osc]) / sampleRate_, 0.0, 0.45);
                sum += bandLimitedSquare(phase_[voice][osc], increment);
                double next = phase_[voice][osc] + increment;
                if (next >= 1.0) next -= std::floor(next);
                phase_[voice][osc] = next;
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(sum / 7.0));
        }
    }
}

// ----------------------------------------------------------------- Downsampler ---

} // namespace abd::axmod::dsp
