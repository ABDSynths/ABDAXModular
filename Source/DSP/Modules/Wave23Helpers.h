#pragma once
#include "Modules/Wave23Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave23modules_detail {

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

// Ruido barato y determinista: xorshift32, sin estado global.
inline std::uint32_t nextRandom(std::uint32_t& state) noexcept
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

inline float nextFloat(std::uint32_t& state) noexcept
{
    return static_cast<float>(nextRandom(state) >> 8) * (1.0f / 16777216.0f);
}

// Reparto de Bjorklund sobre un array fijo de 16 pasos, sin heap.
struct EuclidBuilder
{
    std::array<bool, 16>& out;
    std::array<int, 16> counts{};
    std::array<int, 16> remainders{};
    int pos{0};

    void emit(int level) noexcept
    {
        if (level == -1)
        {
            if (pos < 16) out[static_cast<std::size_t>(pos++)] = false;
            return;
        }
        if (level == -2)
        {
            if (pos < 16) out[static_cast<std::size_t>(pos++)] = true;
            return;
        }
        for (int i = 0; i < counts[static_cast<std::size_t>(level)]; ++i) emit(level - 1);
        if (remainders[static_cast<std::size_t>(level)] != 0) emit(level - 2);
    }
};

inline void buildEuclid(int steps, int pulses, std::array<bool, 16>& out) noexcept
{
    out.fill(false);
    steps = std::clamp(steps, 1, 16);
    if (pulses <= 0) return;
    if (pulses >= steps)
    {
        for (int i = 0; i < steps; ++i) out[static_cast<std::size_t>(i)] = true;
        return;
    }

    EuclidBuilder builder{out};
    int divisor = steps - pulses;
    builder.remainders[0] = pulses;
    int level = 0;
    while (true)
    {
        builder.counts[static_cast<std::size_t>(level)] = divisor / builder.remainders[static_cast<std::size_t>(level)];
        builder.remainders[static_cast<std::size_t>(level + 1)] =
            divisor % builder.remainders[static_cast<std::size_t>(level)];
        divisor = builder.remainders[static_cast<std::size_t>(level)];
        ++level;
        if (builder.remainders[static_cast<std::size_t>(level)] <= 1) break;
    }
    builder.counts[static_cast<std::size_t>(level)] = divisor;
    builder.emit(level);
}

inline double blockSeconds(const ProcessContext& ctx, std::uint32_t samples) noexcept
{
    const double rate = (ctx.sampleRate > 1000.0) ? ctx.sampleRate : 48000.0;
    return static_cast<double>(samples) / rate;
}

} // namespace abd::axmod::dsp::wave23modules_detail
