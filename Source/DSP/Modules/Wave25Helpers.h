#pragma once
#include "Modules/Wave25Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave25modules_detail {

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

inline void setStereoActive(PortBus* outputs) noexcept
{
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

// Coeficiente de caida exponencial para una constante de tiempo en segundos.
inline float decayCoefficient(float seconds, double sampleRate) noexcept
{
    const double sr = sampleRate > 1000.0 ? sampleRate : 48000.0;
    return static_cast<float>(std::exp(-1.0 / (std::max(0.001f, seconds) * sr)));
}

} // namespace abd::axmod::dsp::wave25modules_detail
