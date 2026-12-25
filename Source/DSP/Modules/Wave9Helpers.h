#pragma once
#include "Core/PortBus.h"
#include <cmath>
namespace abd::axmod::dsp::wave9_detail {
inline constexpr float kPi = 3.14159265358979323846f;
inline float sanitize(float value) noexcept { return PortBus::sanitizeSample(value); }
inline float wrap01(float phase) noexcept { return phase - std::floor(phase); }
inline float triangleWave(float phase01) noexcept { return 1.0f - 2.0f * std::abs(2.0f * phase01 - 1.0f); }
} // namespace abd::axmod::dsp::wave9_detail
