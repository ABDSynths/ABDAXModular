#pragma once
#include "Modules/Wave15KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave15ksolotimodules_detail {

inline constexpr double kTwoPi = 6.28318530717958647692;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline double frequencyFromNote(double note, double sampleRate) noexcept
{
    const double hz = 440.0 * std::exp2((note - 69.0) / 12.0);
    return std::clamp(hz / sampleRate, 0.0, 0.45);
}

// PolyBLEP residual used to band-limit the saw discontinuities.
inline double polyBlep(double t, double dt) noexcept
{
    if (dt <= 0.0) return 0.0;
    if (t < dt)
    {
        const double x = t / dt;
        return x + x - x * x - 1.0;
    }
    if (t > 1.0 - dt)
    {
        const double x = (t - 1.0) / dt;
        return x * x + x + x + 1.0;
    }
    return 0.0;
}

inline double sawSample(double phase, double increment) noexcept
{
    return (2.0 * phase - 1.0) - polyBlep(phase, increment);
}

} // namespace abd::axmod::dsp::wave15ksolotimodules_detail
