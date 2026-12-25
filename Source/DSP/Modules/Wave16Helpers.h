#pragma once
#include "Modules/Wave16KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave16ksolotimodules_detail {

inline constexpr double kTwoPi = 6.28318530717958647692;
inline constexpr std::uint32_t kLfsrPolynomial = 0x8Eu;
inline constexpr std::int32_t kLfsrBurstSamples = 255;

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

// Tiempo en muestras para los retardos y las duraciones de puerta.
inline std::int32_t samplesFromSeconds(double seconds, double sampleRate) noexcept
{
    const double clamped = std::clamp(seconds, 0.0005, 2.0);
    const double samples = clamped * sampleRate;
    return static_cast<std::int32_t>(std::clamp(samples, 1.0, sampleRate * 2.0));
}

inline double whiteFrom(std::uint32_t& seed) noexcept
{
    seed = seed * 196314165u + 907633515u;
    const std::int32_t value = static_cast<std::int32_t>(seed) >> 7;
    return static_cast<double>(value) / 16777216.0;
}

} // namespace abd::axmod::dsp::wave16ksolotimodules_detail
