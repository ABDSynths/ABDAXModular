#pragma once
#include "Modules/Wave26KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave26ksolotimodules_detail {

inline constexpr double kTwoPi = 6.28318530717958647692;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

} // namespace abd::axmod::dsp::wave26ksolotimodules_detail
