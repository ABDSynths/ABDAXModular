#pragma once
#include "Modules/Wave34MutableModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace abd::axmod::dsp::wave34_detail {
inline constexpr float kPi = 3.14159265358979323846f;
inline constexpr float kTwoPi = 6.28318530717958647692f;
inline constexpr int kFrameChannels = 4;
inline constexpr int kNumKeyframes = 8;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline float clean(float value) noexcept { return PortBus::sanitizeSample(value); }
inline float clamp01(float value) noexcept { return std::clamp(value, 0.0f, 1.0f); }
inline float clampSigned(float value, float limit = 1.0f) noexcept { return std::clamp(value, -limit, limit); }
inline float norm(float value) noexcept { return clamp01(value); }
inline float safeOutput(float value, float limit = 1.0f) noexcept { return std::isfinite(value) ? clampSigned(value, limit) : 0.0f; }
inline int choice(float value, int maxValue) noexcept { return std::isfinite(value) ? std::clamp(static_cast<int>(std::lround(value)), 0, maxValue) : 0; }
inline float secToCoeff(float seconds, float sampleRate) noexcept { return 1.0f - std::exp(-1.0f / std::max(1.0f, seconds * sampleRate)); }

inline std::uint32_t nextRandom(std::uint32_t& state) noexcept
{
    state = state * 1664525u + 1013904223u;
    return state;
}

inline float random01(std::uint32_t& state) noexcept { return static_cast<float>(nextRandom(state) >> 8) * (1.0f / 16777216.0f); }
inline float randomSigned(std::uint32_t& state) noexcept { return random01(state) * 2.0f - 1.0f; }

inline float quantizeSignedBits(float value, int bits) noexcept
{
    const float clamped = clampSigned(value); const float levels = static_cast<float>(1 << std::clamp(bits, 1, 24)); const float step = 2.0f / (levels - 1.0f);
    const float quantized = std::floor((clamped + 1.0f) / step + 0.5f); return clampSigned(-1.0f + std::clamp(quantized, 0.0f, levels - 1.0f) * step);
}

inline float quantizeSigned8(float value) noexcept { return quantizeSignedBits(value, 8); }

inline float pitchFrequency(float vOct, float coarseSemitones, float sampleRate) noexcept
{
    const float octaves = std::clamp(vOct + coarseSemitones / 12.0f, -4.0f, 5.0f); const float freq = 261.625565f * std::exp2(octaves);
    return std::clamp(freq, 20.0f, sampleRate * 0.24f);
}

// Synthesized keyframes; no external data. Four channels, eight waypoints.
inline constexpr float kKeyframeWaypoints[kNumKeyframes][kFrameChannels] = {
    {1.0f, 0.0f, 0.25f, 0.5f}, {0.75f, 0.25f, 0.5f, 0.25f}, {0.5f, 0.5f, 0.75f, 0.5f}, {0.25f, 0.75f, 1.0f, 0.25f},
    {0.0f, 1.0f, 0.75f, 0.5f}, {0.25f, 0.75f, 0.5f, 0.75f}, {0.5f, 0.5f, 0.25f, 1.0f}, {0.75f, 0.25f, 0.0f, 0.75f},
};

} // namespace abd::axmod::dsp::wave34_detail
