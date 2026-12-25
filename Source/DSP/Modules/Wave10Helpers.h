#pragma once
#include "Modules/Wave10Modules.h"
#include "DspCore/DspFilterFamily.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave10modules_detail {

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float inputSample(const PortBus* inputs, std::uint16_t port, std::size_t sample) noexcept
{
    return inputs != nullptr ? inputs[port].data[0][sample] : 0.0f;
}

inline void setStereoActive(PortBus* outputs, std::uint32_t channels = 1) noexcept
{
    if (outputs == nullptr) return;
    outputs[0].activeChannels = channels;
    outputs[1].activeChannels = channels;
}

} // namespace abd::axmod::dsp::wave10modules_detail
