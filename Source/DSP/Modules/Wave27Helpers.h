#pragma once
#include "Modules/Wave27Modules.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave27_detail {
inline constexpr float kPi = 3.14159265358979323846f;

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float readIn(const PortBus* inputs, std::uint16_t port, std::uint32_t voice, std::uint32_t sample) noexcept
{
    if (inputs == nullptr) return 0.0f;
    return readVoiceSample(inputs[port], voice, sample);
}

// 9 vowel formant triplets (F1, F2, F3 in Hz): A, E, I, O, U, Ae, Oe, Ue, Y
inline constexpr float kFormants[9][3] = {
    {730.0f, 1090.0f, 2440.0f},
    {530.0f, 1840.0f, 2480.0f},
    {270.0f, 2290.0f, 3010.0f},
    {570.0f,  840.0f, 2410.0f},
    {300.0f,  870.0f, 2240.0f},
    {660.0f, 1720.0f, 2410.0f},
    {400.0f, 1600.0f, 2300.0f},
    {310.0f, 1950.0f, 2200.0f},
    {260.0f, 2100.0f, 2800.0f},
};

inline constexpr float kBankFreqs[FilterBankModule::kBands] = {
    50.0f, 75.0f, 110.0f, 170.0f, 250.0f, 380.0f, 570.0f,
    850.0f, 1300.0f, 1900.0f, 2900.0f, 4200.0f, 6400.0f, 8300.0f
};

inline float svfBandpass(float x, float freqHz, float q, double sampleRate, float& ic1eq, float& ic2eq) noexcept
{
    const float sr = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    const float fc = std::clamp(freqHz, 20.0f, sr * 0.42f);
    const float g = std::tan(kPi * fc / sr);
    const float k = 1.0f / std::max(0.5f, q);
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;
    const float v3 = x - ic2eq;
    const float v1 = a1 * ic1eq + a2 * v3;
    const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
    ic1eq = 2.0f * v1 - ic1eq;
    ic2eq = 2.0f * v2 - ic2eq;
    return v1;
}
} // namespace abd::axmod::dsp::wave27_detail
