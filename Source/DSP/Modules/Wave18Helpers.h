#pragma once
#include "Modules/Wave18KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave18ksolotimodules_detail {

// El objeto original avanza su contador una vez por ciclo de control; aqui el
// pulso cambia una vez por bloque de control, la misma cadencia que en el rack.
inline constexpr std::uint32_t kTickSamples = static_cast<std::uint32_t>(kSubBlockSize);

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readInput(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

inline bool risingEdge(float value, float previous) noexcept
{
    return value > 0.0f && previous <= 0.0f;
}

} // namespace abd::axmod::dsp::wave18ksolotimodules_detail
