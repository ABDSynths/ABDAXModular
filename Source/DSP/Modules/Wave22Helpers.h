#pragma once
#include "Modules/Wave22KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave22ksolotimodules_detail {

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

// Tiempo de un bloque de control en segundos (k-rate del objeto original).
inline double blockSeconds(const ProcessContext& ctx, std::uint32_t samples) noexcept
{
    const double rate = (ctx.sampleRate > 1000.0) ? ctx.sampleRate : 48000.0;
    return static_cast<double>(samples) / rate;
}

} // namespace abd::axmod::dsp::wave22ksolotimodules_detail
