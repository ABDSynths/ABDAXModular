#pragma once
#include "Modules/Wave28MutableModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace abd::axmod::dsp::wave28_detail {
inline constexpr double kTwoPi = 6.28318530717958647692;
inline constexpr double kPi = 3.14159265358979323846;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline double hzFromNote(double note) noexcept
{
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

inline std::uint32_t nextWord(std::uint32_t& state) noexcept
{
    state = state * 1664525u + 1013904223u;
    return state;
}

inline float random01(std::uint32_t& state) noexcept
{
    return static_cast<float>(nextWord(state) >> 8) * (1.0f / 16777216.0f);
}

inline float noiseFrom(std::uint32_t& state) noexcept
{
    return random01(state) * 2.0f - 1.0f;
}

inline double wrap01(double value) noexcept
{
    return value - std::floor(value);
}

inline float clampState(float value) noexcept
{
    return std::clamp(value, -8.0f, 8.0f);
}

inline float onePoleCoefficient(double hz, double sampleRate) noexcept
{
    const double rate = std::clamp(hz / std::max(sampleRate, 1.0), 0.0, 0.49);
    return static_cast<float>(1.0 - std::exp(-kTwoPi * rate));
}
extern const std::int16_t kWarpsFold[4097];
} // namespace abd::axmod::dsp::wave28_detail
