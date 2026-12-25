#include "Modules/Wave15KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave15Helpers.h"

namespace abd::axmod::dsp {
using namespace wave15ksolotimodules_detail;

void SupersawModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SupersawModule::reset() noexcept
{
    for (auto& voice : phase_)
        voice.fill(0.0);
}

void SupersawModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::supersaw_pitch)
        coarseSemitones_ = std::clamp(value, -24.0f, 24.0f);
    else if (param == spec::ParamId::supersaw_detune)
        detune_ = std::clamp(value, 0.0f, 1.0f);
}

void SupersawModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;

    constexpr double spread[kSaws] {-1.0, -0.66, -0.34, 0.0, 0.34, 0.66, 1.0};

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& phases = phase_[voice];
        float* out = outputs[0].data[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(coarseSemitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            const double detune = std::clamp(
                static_cast<double>(detune_) + static_cast<double>(readInput(inputs, 1, voice, i)),
                0.0, 1.0);
            const double cents = detune * 50.0;

            double sum = 0.0;
            for (int saw = 0; saw < kSaws; ++saw)
            {
                const double increment = frequencyFromNote(note + spread[saw] * cents / 100.0, sampleRate_);
                double& phase = phases[static_cast<std::size_t>(saw)];
                sum += sawSample(phase, increment);
                phase += increment;
                if (phase >= 1.0) phase -= std::floor(phase);
            }
            out[i] = PortBus::sanitizeSample(static_cast<float>(sum * (0.9 / kSaws)));
        }
    }
}

// -------------------------------------------------------------- Quad sine ---

void QuadSineModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void QuadSineModule::reset() noexcept
{
    phase_.fill(0.0);
}

void QuadSineModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::quad_sine_pitch)
        coarseSemitones_ = std::clamp(value, -24.0f, 24.0f);
}

void QuadSineModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 4, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(coarseSemitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0
                                + static_cast<double>(readInput(inputs, 1, voice, i)) * 12.0;
            const double increment = frequencyFromNote(note, sampleRate_);

            for (std::uint32_t offset = 0; offset < 4; ++offset)
            {
                const double shifted = phase + static_cast<double>(offset) * 0.25;
                outputs[offset].data[voice][i] = PortBus::sanitizeSample(
                    static_cast<float>(std::sin(kTwoPi * shifted)));
            }

            phase += increment;
            if (phase >= 1.0) phase -= std::floor(phase);
        }
        phase_[voice] = phase;
    }
}

// --------------------------------------------------------- Schmitt trigger ---

void SchmittTriggerModule::prepare(double, std::uint32_t) noexcept
{
    reset();
}

void SchmittTriggerModule::reset() noexcept
{
    high_.fill(false);
}

void SchmittTriggerModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::schmitt_trigger_hysteresis)
        hysteresis_ = std::clamp(value, 0.0f, 1.0f);
}

void SchmittTriggerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;
    const float band = 0.5f * hysteresis_;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        bool high = high_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i);
            if (!high && in > band) high = true;
            else if (high && in < -band) high = false;
            outputs[0].data[voice][i] = high ? 1.0f : -1.0f;
        }
        high_[voice] = high;
    }
}

// ----------------------------------------------------------- Multimode SVF ---

} // namespace abd::axmod::dsp
