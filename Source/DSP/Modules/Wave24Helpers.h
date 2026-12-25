#pragma once
#include "Modules/Wave24Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave24modules_detail {

inline constexpr float kTwoPi = 6.283185307179586f;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline bool isHigh(float value) noexcept { return value > 0.5f; }

// Ruido determinista por voz: xorshift32, sin estado global ni heap.
inline std::uint32_t nextRandom(std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline float nextBipolar(std::uint32_t& state) noexcept
{
    return static_cast<float>(nextRandom(state) >> 8) * (1.0f / 16777216.0f) * 2.0f - 1.0f;
}

// Frecuencia de una nota MIDI (float) limitada a un rango audible seguro.
inline float noteToHz(float note, float low, float high) noexcept
{
    const float hz = 440.0f * std::exp2((note - 69.0f) / 12.0f);
    return std::clamp(hz, low, high);
}

inline float decayCoefficient(float seconds, double sampleRate) noexcept
{
    const double sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    return static_cast<float>(std::exp(-1.0 / (std::max(0.001f, seconds) * sr)));
}

inline float morphWave(float phase, float shape) noexcept
{
    const float sine = std::sin(kTwoPi * phase);
    const float tri = 1.0f - 4.0f * std::abs(phase - 0.5f);
    const float saw = 2.0f * phase - 1.0f;
    const float pulse = phase < 0.5f ? 1.0f : -1.0f;

    const float position = std::clamp(shape, 0.0f, 1.0f) * 3.0f;
    const int index = std::min(2, static_cast<int>(position));
    const float frac = position - static_cast<float>(index);
    const float from = index == 0 ? sine : (index == 1 ? tri : saw);
    const float to = index == 0 ? tri : (index == 1 ? saw : pulse);
    return from + (to - from) * frac;
}

} // namespace abd::axmod::dsp::wave24modules_detail
