#include "Modules/Wave28MutableModules.h"
#include "Modules/Wave28Helpers.h"
#include "Modules/Wave28GridsPatterns.h"

namespace abd::axmod::dsp {
using namespace wave28_detail;

namespace {
inline float warpsSoftLimit(float x) noexcept
{
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}

inline float warpsDiode(float x) noexcept
{
    const float sign = x > 0.0f ? 1.0f : -1.0f;
    float deadZone = std::fabs(x) - 0.667f;
    deadZone += std::fabs(deadZone);
    deadZone *= deadZone;
    return 0.04324765822726063f * deadZone * sign;
}

inline int warpsClip16(float value) noexcept
{
    const int v = static_cast<int>(value * 32768.0f);
    return v < -32768 ? -32768 : (v > 32767 ? 32767 : v);
}
} // namespace

void MiWarpsModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MiWarpsModule::reset() noexcept
{
    sampleRate_ = sampleRate_ > 1000.0 ? sampleRate_ : 48000.0;
}

void MiWarpsModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_warps_algorithm: algorithm_ = std::clamp(value, 0.0f, 4.0f); break;
        case spec::ParamId::mi_warps_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_warps_level_1: level1_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_warps_level_2: level2_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void MiWarpsModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 2, channels);

    const float t = std::clamp((timbre_ + readInput(inputs, 3, 0, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
    const float gain1 = level1_ * (1.0f / 100.0f);
    const float gain2 = level2_ * (1.0f / 100.0f);
    const float position = std::clamp(algorithm_ + readInput(inputs, 2, 0, 0) * 5.0f, 0.0f, 4.0f);
    const int a0 = static_cast<int>(position);
    const int a1 = std::min(a0 + 1, 4);
    const float frac = position - static_cast<float>(a0);

    // Warps ordena sus algoritmos asi: XFADE, FOLD, anillo analogico, anillo
    // digital y XOR; `algorithm` 0..4 los selecciona y su CV los funde.
    const auto skewed = [&](int index) noexcept {
        // parameters.h: cada algoritmo lleva su propio skew del parametro.
        const float skew = static_cast<float>(index) * 0.125f;
        return t * (1.0f + skew * (t - 1.0f));
    };

    const auto algorithm = [&](int index, float x, float y) noexcept {
        // En Warps la entrada izquierda es la portadora y la derecha el modulador.
        const float p = skewed(index);
        switch (index)
        {
            case 0: // XFADE: lut_xfade_in/out, curva de potencia constante.
            {
                const float fade = std::clamp(1.04f * p - 0.02f, 0.0f, 1.0f) * 1.5707963f;
                return y * std::sin(fade) * 0.70710678f + x * std::cos(fade) * 0.70710678f;
            }
            case 1: // FOLD: suma con producto y la curva bipolar de Warps.
            {
                float sum = x + y + x * y * 0.25f;
                sum *= 0.02f + p;
                const float tableIndex = std::clamp(sum * 892.37469f + 2048.0f, 0.0f, 4095.0f);
                const int i = static_cast<int>(tableIndex);
                const float frac = tableIndex - static_cast<float>(i);
                const float a = static_cast<float>(kWarpsFold[i]) * (1.0f / 32768.0f);
                const float b = static_cast<float>(kWarpsFold[i + 1]) * (1.0f / 32768.0f);
                return a + (b - a) * frac;
            }
            case 2: // ANALOG RING MODULATION: diodo de Parker y recorte suave.
            {
                const float carrier = x * 2.0f;
                float ring = warpsDiode(y + carrier) + warpsDiode(y - carrier);
                ring *= 4.0f + p * 24.0f;
                return warpsSoftLimit(ring);
            }
            case 3: // DIGITAL RING MODULATION.
            {
                const float ring = 4.0f * x * y * (1.0f + p * 8.0f);
                return ring / (1.0f + std::fabs(ring));
            }
            default: // XOR de bits sobre las muestras de 16 bits.
            {
                const float bits = static_cast<float>(warpsClip16(y) ^ warpsClip16(x))
                    * (1.0f / 32768.0f);
                const float sum = (x + y) * 0.7f;
                return sum + (bits - sum) * p;
            }
        }
    };

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readInput(inputs, 0, voice, i) * gain1;
            const float y = readInput(inputs, 1, voice, i) * gain2;
            const float out0 = algorithm(a0, x, y);
            const float out1 = algorithm(a1, x, y);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(out0 + (out1 - out0) * frac);
            outputs[1].data[voice][i] = PortBus::sanitizeSample((x + y) * 0.5f);
        }
    }
}

// ---------------------------------------------------------------- mi_ripples ---

} // namespace abd::axmod::dsp
