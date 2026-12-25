#include "Modules/Wave19KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave19Helpers.h"

namespace abd::axmod::dsp {
using namespace wave19ksolotimodules_detail;

void TriVcoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void TriVcoModule::reset() noexcept
{
    phase_.fill(0.0);
    triangle_.fill(0.0);
}

void TriVcoModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::tri_vco_pitch)
        semitones_ = std::clamp(value, -24.0f, 24.0f);
}

void TriVcoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        double triangle = triangle_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(semitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            const double increment = std::clamp(hzFromNote(note) / sampleRate_, 0.0, 0.45);
            const double square = bandLimitedSquare(phase, increment);

            // La triangular es la integral de la cuadrada; la fuga evita que la
            // continua se vaya acumulando entre notas.
            triangle += 4.0 * increment * square;
            triangle *= 0.9995;
            triangle = std::clamp(triangle, -1.0, 1.0);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(triangle));

            phase += increment;
            if (phase >= 1.0) phase -= std::floor(phase);
        }
        phase_[voice] = phase;
        triangle_[voice] = triangle;
    }
}

// ------------------------------------------------------------- Sync square ---

void SyncSquareModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void SyncSquareModule::reset() noexcept
{
    phase_.fill(0.0);
    prevSync_.fill(0.0f);
}

void SyncSquareModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::sync_square_pitch)
        semitones_ = std::clamp(value, -24.0f, 24.0f);
}

void SyncSquareModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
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

            const double note = 60.0 + static_cast<double>(semitones_)
                                + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            const double increment = std::clamp(hzFromNote(note) / sampleRate_, 0.0, 0.45);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(
                static_cast<float>(bandLimitedSquare(phase, increment)));

            phase += increment;
            if (phase >= 1.0) phase -= std::floor(phase);
        }
        phase_[voice] = phase;
        prevSync_[voice] = prevSync;
    }
}

// ------------------------------------------------------------- Looping ADSR ---

} // namespace abd::axmod::dsp
