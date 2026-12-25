#pragma once
#include "Modules/Wave17KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
namespace abd::axmod::dsp::wave17ksolotimodules_detail {

inline constexpr double kTwoPi = 6.28318530717958647692;
// Polinomio maximal de 16 bits x^16 + x^5 + x^3 + x^2 + 1, en la forma que
// encaja con el desplazamiento a la derecha: incluye el bit de salida, asi que
// el registro no se queda bloqueado en cero.
inline constexpr std::uint32_t kLfsrSeqTaps = 0x002Du;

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

inline std::uint32_t parityOf(std::uint32_t value) noexcept
{
    value ^= value >> 16;
    value ^= value >> 8;
    value ^= value >> 4;
    value ^= value >> 2;
    value ^= value >> 1;
    return value & 1u;
}

inline double dbToGain(double db) noexcept
{
    return std::pow(10.0, db / 40.0);
}

// Coeficiente de suavizado exponencial para un tiempo en milisegundos.
inline double smoothingCoef(double ms, double sampleRate) noexcept
{
    const double tau = std::max(0.0005, ms / 1000.0);
    return 1.0 - std::exp(-1.0 / (tau * sampleRate));
}

struct BiquadCoefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

inline BiquadCoefficients makePeak(double hz, double q, double db, double sampleRate) noexcept
{
    const double a = dbToGain(db);
    const double w0 = kTwoPi * std::clamp(hz, 20.0, sampleRate * 0.45) / sampleRate;
    const double cw = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + alpha / a;
    BiquadCoefficients c;
    c.b0 = (1.0 + alpha * a) / a0;
    c.b1 = (-2.0 * cw) / a0;
    c.b2 = (1.0 - alpha * a) / a0;
    c.a1 = (-2.0 * cw) / a0;
    c.a2 = (1.0 - alpha / a) / a0;
    return c;
}

inline BiquadCoefficients makeLowShelf(double hz, double db, double sampleRate) noexcept
{
    const double a = dbToGain(db);
    const double w0 = kTwoPi * std::clamp(hz, 20.0, sampleRate * 0.45) / sampleRate;
    const double cw = std::cos(w0);
    const double beta = 2.0 * std::sqrt(a) * (std::sin(w0) / std::sqrt(2.0));
    const double ap = a + 1.0;
    const double am = a - 1.0;
    const double a0 = ap + am * cw + beta;
    BiquadCoefficients c;
    c.b0 = (a * (ap - am * cw + beta)) / a0;
    c.b1 = (2.0 * a * (am - ap * cw)) / a0;
    c.b2 = (a * (ap - am * cw - beta)) / a0;
    c.a1 = (-2.0 * (am + ap * cw)) / a0;
    c.a2 = (ap + am * cw - beta) / a0;
    return c;
}

inline BiquadCoefficients makeHighShelf(double hz, double db, double sampleRate) noexcept
{
    const double a = dbToGain(db);
    const double w0 = kTwoPi * std::clamp(hz, 20.0, sampleRate * 0.45) / sampleRate;
    const double cw = std::cos(w0);
    const double beta = 2.0 * std::sqrt(a) * (std::sin(w0) / std::sqrt(2.0));
    const double ap = a + 1.0;
    const double am = a - 1.0;
    const double a0 = ap - am * cw + beta;
    BiquadCoefficients c;
    c.b0 = (a * (ap + am * cw + beta)) / a0;
    c.b1 = (-2.0 * a * (am + ap * cw)) / a0;
    c.b2 = (a * (ap + am * cw - beta)) / a0;
    c.a1 = (2.0 * (am - ap * cw)) / a0;
    c.a2 = (ap - am * cw - beta) / a0;
    return c;
}

} // namespace abd::axmod::dsp::wave17ksolotimodules_detail
