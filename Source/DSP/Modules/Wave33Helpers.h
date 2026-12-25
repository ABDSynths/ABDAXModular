#pragma once
#include "Modules/Wave33MutableModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace abd::axmod::dsp::wave33_detail {
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr int kStageTypes = 3;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline float clean(float value) noexcept
{
    return PortBus::sanitizeSample(value);
}

inline float clamp01(float value) noexcept
{
    return std::clamp(value, 0.0f, 1.0f);
}

inline float clampSigned(float value, float limit = 1.0f) noexcept
{
    return std::clamp(value, -limit, limit);
}

inline float safeOutput(float value, float limit = 1.0f) noexcept
{
    return std::isfinite(value) ? clampSigned(value, limit) : 0.0f;
}

inline float norm127(float value) noexcept
{
    return clamp01(value / 127.0f);
}

inline int choice(float value, int maxValue) noexcept
{
    if (!std::isfinite(value)) return 0;
    return std::clamp(static_cast<int>(std::lround(value)), 0, maxValue);
}

inline float generatedTarget(int segment) noexcept
{
    static constexpr float kTargets[6] = {1.0f, 0.35f, 0.65f, 0.1f, 0.8f, 0.45f};
    return kTargets[std::clamp(segment, 0, 5)];
}

} // namespace abd::axmod::dsp::wave33_detail
