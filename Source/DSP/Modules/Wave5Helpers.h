#pragma once
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave5_detail {
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kC4Hz = 261.6255653f;

inline float wrap01(float x) noexcept
{
    return x - std::floor(x);
}

inline float polyBlep(float t, float dt) noexcept
{
    if (dt <= 0.0f) return 0.0f;
    if (t < dt)
    {
        const float u = t / dt;
        return u + u - u * u - 1.0f;
    }
    if (t > 1.0f - dt)
    {
        const float u = (t - 1.0f) / dt;
        return u * u + u + u + 1.0f;
    }
    return 0.0f;
}

inline float finiteOrZero(float v) noexcept
{
    return std::isfinite(v) ? v : 0.0f;
}

inline float clampOut(float v) noexcept
{
    return std::clamp(finiteOrZero(v), -1.0f, 1.0f);
}

inline float onePoleCoeff(float hz, float sr) noexcept
{
    const float safeHz = std::clamp(hz, 1.0f, sr * 0.45f);
    return 1.0f - std::exp(-2.0f * kPi * safeHz / sr);
}

} // namespace abd::axmod::dsp::wave5_detail
