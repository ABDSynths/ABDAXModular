#pragma once
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::ksoloti_detail {
inline constexpr double kTwoPi = 6.28318530717958647692;

inline int noteForPitch(float vOct) noexcept
{
    return std::clamp(60 + static_cast<int>(std::lround(static_cast<double>(vOct) * 12.0)), 0, 127);
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}
} // namespace abd::axmod::dsp::ksoloti_detail
