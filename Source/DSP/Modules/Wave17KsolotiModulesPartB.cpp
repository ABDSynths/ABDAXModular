#include "Modules/Wave17KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave17Helpers.h"

namespace abd::axmod::dsp {
using namespace wave17ksolotimodules_detail;

void Demux8Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void Demux8Module::reset() noexcept
{
    for (auto& voice : level_)
        voice.fill(0.0f);
}

void Demux8Module::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::demux_8_rise)
        riseMs_ = std::clamp(value, 1.0f, 2000.0f);
    else if (param == spec::ParamId::demux_8_fall)
        fallMs_ = std::clamp(value, 1.0f, 2000.0f);
}

void Demux8Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 10);
    for (std::uint16_t out = 0; out < 8; ++out)
        outputs[out].activeChannels = channels;

    const double rise = smoothingCoef(static_cast<double>(riseMs_), sampleRate_);
    const double fall = smoothingCoef(static_cast<double>(fallMs_), sampleRate_);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto levels = level_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float select = std::clamp(readInput(inputs, 9, voice, i), 0.0f, 1.0f);
            const int selected = std::min(7, static_cast<int>(select * 8.0f));
            const float source = readInput(inputs, 0, voice, i);

            for (std::uint16_t out = 0; out < 8; ++out)
            {
                const float fallback = readInput(inputs, static_cast<std::uint16_t>(out + 1), voice, i);
                const float target = (static_cast<int>(out) == selected) ? source : fallback;
                const double coef = (target > levels[out]) ? rise : fall;
                levels[out] += static_cast<float>((static_cast<double>(target) - static_cast<double>(levels[out])) * coef);
                outputs[out].data[voice][i] = PortBus::sanitizeSample(levels[out]);
            }
        }
        level_[voice] = levels;
    }
}

// -------------------------------------------------------------- Graphic EQ 5 ---

void GraphicEqModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    gainDb_.fill(0.0f);
    reset();
}

void GraphicEqModule::reset() noexcept
{
    for (auto& voice : state_)
        voice.fill(0.0);
}

void GraphicEqModule::setParam(spec::ParamId param, float value) noexcept
{
    const float db = std::clamp(value, -9.0f, 9.0f);
    switch (param)
    {
        case spec::ParamId::graphic_eq_low: gainDb_[0] = db; break;
        case spec::ParamId::graphic_eq_low_mid: gainDb_[1] = db; break;
        case spec::ParamId::graphic_eq_mid: gainDb_[2] = db; break;
        case spec::ParamId::graphic_eq_high_mid: gainDb_[3] = db; break;
        case spec::ParamId::graphic_eq_high: gainDb_[4] = db; break;
        default: break;
    }
}

void GraphicEqModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    BiquadCoefficients coefficients[kBands] = {
        makeLowShelf(100.0, static_cast<double>(gainDb_[0]), sampleRate_),
        makePeak(300.0, 0.9, static_cast<double>(gainDb_[1]), sampleRate_),
        makePeak(1000.0, 0.9, static_cast<double>(gainDb_[2]), sampleRate_),
        makePeak(3500.0, 0.9, static_cast<double>(gainDb_[3]), sampleRate_),
        makeHighShelf(6000.0, static_cast<double>(gainDb_[4]), sampleRate_),
    };

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto memory = state_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            double sample = static_cast<double>(readInput(inputs, 0, voice, i));
            for (int band = 0; band < kBands; ++band)
            {
                // Forma directa II transpuesta: dos estados por banda.
                const BiquadCoefficients& c = coefficients[band];
                double& z1 = memory[static_cast<std::size_t>(band * 2)];
                double& z2 = memory[static_cast<std::size_t>(band * 2 + 1)];
                const double y = c.b0 * sample + z1;
                z1 = c.b1 * sample - c.a1 * y + z2;
                z2 = c.b2 * sample - c.a2 * y;
                sample = y;
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(sample));
        }
        state_[voice] = memory;
    }
}

// ------------------------------------------------------------- Allpass section ---

void AllpassSectionModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void AllpassSectionModule::reset() noexcept
{
    inputLine_.fill(0.0f);
    outputLine_.fill(0.0f);
    write_ = 0;
}

void AllpassSectionModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::allpass_section_g)
        gain_ = std::clamp(value, 0.0f, 0.95f);
    else if (param == spec::ParamId::allpass_section_delay)
        delayMs_ = std::clamp(value, 1.0f, 200.0f);
}

void AllpassSectionModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    const double seconds = static_cast<double>(delayMs_) / 1000.0;
    const auto delaySamples = static_cast<std::uint32_t>(
        std::clamp(seconds * sampleRate_, 1.0, static_cast<double>(kMaxSamples - 1)));
    const float gain = gain_;

    // Celda mono: una sola linea de retardo, alimentada por la voz 0 y copiada a
    // todas las voces de salida. Asi dos notas simultaneas nunca comparten estado.
    std::array<float, kSubBlockSize> mono{};
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float x = readInput(inputs, 0, 0, i);
        const std::uint32_t readIndex = (write_ + kMaxSamples - delaySamples) % kMaxSamples;
        const float delayedIn = inputLine_[readIndex];
        const float delayedOut = outputLine_[readIndex];
        const float y = PortBus::sanitizeSample(-gain * x + delayedIn + gain * delayedOut);
        inputLine_[write_] = x;
        outputLine_[write_] = y;
        write_ = (write_ + 1u) % kMaxSamples;
        mono[i] = y;
    }

    for (std::uint32_t voice = 0; voice < channels; ++voice)
        for (std::uint32_t i = 0; i < n; ++i)
            outputs[0].data[voice][i] = mono[i];
}

} // namespace abd::axmod::dsp
