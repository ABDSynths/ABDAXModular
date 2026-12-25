#pragma once
#include "Modules/Wave27MutableModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave27m_detail {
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

inline float noiseFrom(std::uint32_t& state) noexcept
{
    return static_cast<float>(nextWord(state) >> 9) * (1.0f / 4194304.0f) - 1.0f;
}

inline float clampState(float value) noexcept
{
    return std::clamp(value, -8.0f, 8.0f);
}
} // namespace abd::axmod::dsp::wave27m_detail
