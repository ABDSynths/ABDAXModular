#pragma once

#include "Modules/Wave11Modules.h"

#include <algorithm>
#include <array>

namespace abd::axmod::dsp::wave11_detail {

inline constexpr std::size_t kSampleTableSize = 48000;
using SampleTable = std::array<float, kSampleTableSize>;
using SampleTables = std::array<SampleTable, 4>;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float inputSample(const PortBus* inputs, std::uint16_t port, std::size_t sample) noexcept
{
    return inputs != nullptr ? inputs[port].data[0][sample] : 0.0f;
}

inline void setStereoActive(PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    outputs[0].activeChannels = 2;
    outputs[1].activeChannels = 2;
}

} // namespace abd::axmod::dsp::wave11_detail
