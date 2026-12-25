#pragma once
#include "Modules/Wave12Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave12modules_detail {

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline const float* channelPtr(const PortBus* inputs, std::uint16_t port, std::uint32_t channel,
                        std::array<float, kSubBlockSize>& silence) noexcept
{
    if (inputs == nullptr) return silence.data();
    return inputs[port].data[channel];
}

} // namespace abd::axmod::dsp::wave12modules_detail
