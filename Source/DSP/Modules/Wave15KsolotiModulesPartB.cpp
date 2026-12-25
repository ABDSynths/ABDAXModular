#include "Modules/Wave15KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave15Helpers.h"

namespace abd::axmod::dsp {
using namespace wave15ksolotimodules_detail;

void MultimodeSvfModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void MultimodeSvfModule::reset() noexcept
{
    ic1_.fill(0.0);
    ic2_.fill(0.0);
}

void MultimodeSvfModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::multimode_svf_cutoff)
        cutoff_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::multimode_svf_resonance)
        resonance_ = std::clamp(value, 0.0f, 1.0f);
}

void MultimodeSvfModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 3, channels);

    const double maxHz = sampleRate_ * 0.45;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double ic1 = ic1_[voice];
        double ic2 = ic2_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double cutoff = std::clamp(
                static_cast<double>(cutoff_) + static_cast<double>(readInput(inputs, 1, voice, i)),
                0.0, 1.0);
            const double reso = std::clamp(
                static_cast<double>(resonance_) + static_cast<double>(readInput(inputs, 2, voice, i)),
                0.0, 1.0);
            const double hz = std::clamp(20.0 * std::exp2(cutoff * 10.0), 20.0, maxHz);
            const double g = std::tan(3.14159265358979323846 * hz / sampleRate_);
            const double k = 1.0 / (0.5 + reso * 19.5);

            const double v0 = static_cast<double>(readInput(inputs, 0, voice, i));
            const double a1 = 1.0 / (1.0 + g * (g + k));
            const double a2 = g * a1;
            const double a3 = g * a2;
            const double v3 = v0 - ic2;
            const double v1 = a1 * ic1 + a2 * v3;
            const double v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0 * v1 - ic1;
            ic2 = 2.0 * v2 - ic2;

            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(v2));
            outputs[1].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(v1));
            outputs[2].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(v0 - k * v1 - v2));
        }
        ic1_[voice] = ic1;
        ic2_[voice] = ic2;
    }
}

// --------------------------------------------------------------- Sync saw ---

void SyncSawModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SyncSawModule::reset() noexcept
{
    phase_.fill(0.0);
    prevSync_.fill(0.0f);
}

void SyncSawModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::sync_saw_pitch)
        coarseSemitones_ = std::clamp(value, -24.0f, 24.0f);
}

void SyncSawModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        float prevSync = prevSync_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float sync = readInput(inputs, 1, voice, i);
            if (sync > 0.0f && prevSync <= 0.0f) phase = 0.0;
            prevSync = sync;

            const double note = 60.0 + static_cast<double>(coarseSemitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            const double increment = frequencyFromNote(note, sampleRate_);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(
                static_cast<float>(sawSample(phase, increment)));

            phase += increment;
            if (phase >= 1.0) phase -= std::floor(phase);
        }
        phase_[voice] = phase;
        prevSync_[voice] = prevSync;
    }
}

} // namespace abd::axmod::dsp
