#include "Modules/Wave22KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave22Helpers.h"

namespace abd::axmod::dsp {
using namespace wave22ksolotimodules_detail;

void LeakyIntegratorModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void LeakyIntegratorModule::reset() noexcept { value_.fill(0.0f); }

void LeakyIntegratorModule::setParam(spec::ParamId, float) noexcept {}

void LeakyIntegratorModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        // El objeto original suma a ritmo de control y se descarga 1/16384 por bloque.
        float value = value_[voice] + readInput(inputs, 0, voice, 0);
        value -= value * (1.0f / 16384.0f);
        value = std::clamp(PortBus::sanitizeSample(value), -1.0f, 1.0f);
        value_[voice] = value;
        for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[voice][i] = value;
    }
}

// ------------------------------------------------------------------- CV wrap ---

void CvWrapModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void CvWrapModule::reset() noexcept {}

void CvWrapModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::cv_wrap_bits) bits_ = std::clamp(value, 0.0f, 27.0f);
}

void CvWrapModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    const float scale = std::exp2(bits_);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            // (valor << bits) & mascara positiva: el resto de la division por 1.0.
            const float scaled = readInput(inputs, 0, voice, i) * scale;
            float wrapped = scaled - std::floor(scaled);
            if (!(wrapped >= 0.0f) || wrapped >= 1.0f) wrapped = 0.0f;
            outputs[0].data[voice][i] = wrapped;
        }
    }
}

// ---------------------------------------------------------------- Pulse timer ---

void PulseTimerModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void PulseTimerModule::reset() noexcept
{
    ticks_.fill(0);
    latched_.fill(0.0f);
    running_.fill(false);
    startHigh_.fill(false);
    stopHigh_.fill(false);
}

void PulseTimerModule::setParam(spec::ParamId, float) noexcept {}

void PulseTimerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);
    const float perTick = static_cast<float>(blockSeconds(ctx, n));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        const bool startNow = isHigh(readInput(inputs, 0, voice, 0));
        const bool stopNow = isHigh(readInput(inputs, 1, voice, 0));

        if (startNow && !startHigh_[voice])
        {
            ticks_[voice] = 0;
            running_[voice] = true;
        }
        if (stopNow && !stopHigh_[voice] && running_[voice])
            latched_[voice] = static_cast<float>(ticks_[voice]) * perTick;

        startHigh_[voice] = startNow;
        stopHigh_[voice] = stopNow;
        ticks_[voice] = std::min<std::uint32_t>(ticks_[voice] + 1u, 1u << 24);

        const float out = latched_[voice];
        for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[voice][i] = out;
    }
}

// ------------------------------------------------------------------ Allpass CV ---

void AllpassCvModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void AllpassCvModule::reset() noexcept
{
    inputLine_.fill(0.0f);
    outputLine_.fill(0.0f);
    write_ = 0;
}

void AllpassCvModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::allpass_cv_delay) delayMs_ = std::clamp(value, 1.0f, 200.0f);
}

void AllpassCvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    const double seconds = static_cast<double>(delayMs_) / 1000.0;
    const auto delaySamples = static_cast<std::uint32_t>(
        std::clamp(seconds * sampleRate_, 1.0, static_cast<double>(kMaxSamples - 1)));

    // Celda mono, como la del objeto original: la voz 0 alimenta la linea y el
    // resultado se copia a todas las voces conectadas.
    std::array<float, kSubBlockSize> mono{};
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float gain = std::clamp(readInput(inputs, 1, 0, i), 0.0f, 0.95f);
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
        for (std::uint32_t i = 0; i < n; ++i) outputs[0].data[voice][i] = mono[i];
}

// ----------------------------------------------------------------- Polarizer ---

} // namespace abd::axmod::dsp
