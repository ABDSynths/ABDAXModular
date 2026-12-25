#pragma once
#include "Core/PortBus.h"
namespace abd::axmod::dsp::wave8_detail {
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline float sanitize(float value) noexcept { return PortBus::sanitizeSample(value); }
} // namespace abd::axmod::dsp::wave8_detail
