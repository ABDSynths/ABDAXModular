#pragma once
#include "Modules/Wave19KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave19ksolotimodules_detail {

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

// Resto de polyBLEP para suavizar los saltos de una onda cuadrada.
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

inline double bandLimitedSquare(double phase, double increment) noexcept
{
    double value = (phase < 0.5) ? 1.0 : -1.0;
    value += polyBlep(phase, increment);
    double shifted = phase + 0.5;
    if (shifted >= 1.0) shifted -= 1.0;
    value -= polyBlep(shifted, increment);
    return value;
}

inline double hzFromNote(double note) noexcept
{
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

// Coeficiente de una rampa exponencial para un tiempo en segundos.
inline double timeCoef(double seconds, double sampleRate) noexcept
{
    const double tau = std::max(0.0005, seconds);
    return 1.0 - std::exp(-1.0 / (tau * sampleRate));
}

} // namespace abd::axmod::dsp::wave19ksolotimodules_detail
