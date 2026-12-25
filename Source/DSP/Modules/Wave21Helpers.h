#pragma once
#include "Modules/Wave21KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave21ksolotimodules_detail {

inline constexpr double kPi = 3.14159265358979323846;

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

inline double hzFromNote(double note) noexcept
{
    return 440.0 * std::exp2((note - 69.0) / 12.0);
}

// Coeficientes del filtro de estado variable en forma topologica (TPT).
struct SvfCoefs
{
    float a1;
    float a2;
    float a3;
    float damping;
};

inline SvfCoefs svfCoefs(double hz, float resonance, double sampleRate) noexcept
{
    const double rate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    const double g = std::tan(kPi * std::clamp(hz, 20.0, rate * 0.45) / rate);
    const double damping = 1.0 / (0.5 + static_cast<double>(std::clamp(resonance, 0.0f, 1.0f)) * 11.5);
    const double a1 = 1.0 / (1.0 + g * (g + damping));
    const double a2 = g * a1;
    return { static_cast<float>(a1), static_cast<float>(a2), static_cast<float>(g * a2),
             static_cast<float>(damping) };
}

// Frecuencia de corte en semitonos sobre 1 kHz, con el CV sumando +-24 semitonos.
inline double cutoffFromSemitones(float semitones) noexcept
{
    return 1000.0 * std::exp2(static_cast<double>(semitones) / 12.0);
}

} // namespace abd::axmod::dsp::wave21ksolotimodules_detail
