#include "Modules/Wave25Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave25Helpers.h"

namespace abd::axmod::dsp {
using namespace wave25modules_detail;

void ClockMultiplierModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void ClockMultiplierModule::reset() noexcept
{
    step_ = static_cast<float>(sampleRate_) * 0.25f;
    countdown_ = -1.0f;
    pulseLeft_ = 0.0f;
    counter_ = 0.0f;
    emitted_ = 0;
    prevClock_ = false;
    prevReset_ = false;
}

void ClockMultiplierModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::clock_multiplier_mult: mult_ = std::clamp(static_cast<int>(value + 0.5f), 1, 16); break;
        case spec::ParamId::clock_multiplier_swing: swing_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

float ClockMultiplierModule::delayUntilNextPulse() const noexcept
{
    // Los pulsos alternan largo/corto; con swing 0.5 ambos valen `step_`.
    const bool even = ((emitted_ - 1) % 2) == 0;
    const float factor = even ? swing_ : 1.0f - swing_;
    return std::max(1.0f, step_ * 2.0f * factor);
}

void ClockMultiplierModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 1, 1);

    const float sr = static_cast<float>(sampleRate_);
    const float pulseWidth = std::max(1.0f, sr * 0.001f);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        counter_ += 1.0f;
        const bool clockNow = isHigh(readInput(inputs, 0, 0, i));
        const bool resetNow = isHigh(readInput(inputs, 1, 0, i));

        if (resetNow && !prevReset_)
        {
            emitted_ = 0;
            countdown_ = -1.0f;
            pulseLeft_ = 0.0f;
            counter_ = 0.0f;
        }
        prevReset_ = resetNow;

        if (clockNow && !prevClock_)
        {
            // El primer reloj fija el periodo; sin referencia previa se asume 1 s.
            const float interval = counter_ > 2.0f ? counter_ : std::max(4.0f * step_, 4.0f);
            step_ = interval / static_cast<float>(mult_);
            pulseLeft_ = pulseWidth;
            emitted_ = 1;
            countdown_ = mult_ > 1 ? delayUntilNextPulse() : -1.0f;
            counter_ = 0.0f;
        }
        prevClock_ = clockNow;

        if (countdown_ > 0.0f)
        {
            countdown_ -= 1.0f;
            if (countdown_ <= 0.0f && emitted_ < mult_)
            {
                pulseLeft_ = pulseWidth;
                emitted_ += 1;
                countdown_ = emitted_ < mult_ ? delayUntilNextPulse() : -1.0f;
            }
        }

        if (pulseLeft_ > 0.0f)
        {
            pulseLeft_ -= 1.0f;
            outputs[0].data[0][i] = 1.0f;
        }
        else
        {
            outputs[0].data[0][i] = 0.0f;
        }
    }
}

// ── precision_adder ──────────────────────────────────────────────────────

void PrecisionAdderModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::precision_adder_gain_a: gainA_ = std::clamp(value, -2.0f, 2.0f); break;
        case spec::ParamId::precision_adder_gain_b: gainB_ = std::clamp(value, -2.0f, 2.0f); break;
        case spec::ParamId::precision_adder_gain_c: gainC_ = std::clamp(value, -2.0f, 2.0f); break;
        case spec::ParamId::precision_adder_offset: offset_ = std::clamp(value, -2.0f, 2.0f); break;
        default: break;
    }
}

void PrecisionAdderModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 1, 1);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float a = readInput(inputs, 0, 0, i) * gainA_;
        const float b = readInput(inputs, 1, 0, i) * gainB_;
        const float c = readInput(inputs, 2, 0, i) * gainC_;
        outputs[0].data[0][i] = PortBus::sanitizeSample(a + b + c + offset_);
    }
}

// ── peak_hold ────────────────────────────────────────────────────────────

void PeakHoldModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void PeakHoldModule::reset() noexcept { peak_ = 0.0f; }

void PeakHoldModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::peak_hold_decay: decay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::peak_hold_threshold: threshold_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void PeakHoldModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 1, 1);

    const float coefficient = decayCoefficient(0.002f + 3.0f * decay_, sampleRate_);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        if (isHigh(readInput(inputs, 1, 0, i)))
        {
            peak_ = 0.0f;
        }
        else
        {
            const float input = readInput(inputs, 0, 0, i);
            peak_ *= coefficient;
            if (input > peak_) peak_ = input;
            if (peak_ < threshold_) peak_ = 0.0f;
        }
        outputs[0].data[0][i] = PortBus::sanitizeSample(peak_);
    }
}

// ── stereo_width ─────────────────────────────────────────────────────────

} // namespace abd::axmod::dsp
