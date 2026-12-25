#include "Modules/Wave16KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave16Helpers.h"

namespace abd::axmod::dsp {
using namespace wave16ksolotimodules_detail;

void NotchFilterModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void NotchFilterModule::reset() noexcept
{
    for (auto& voice : state_)
        voice.fill(0.0);
}

void NotchFilterModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::notch_filter_pitch)
        pitch_ = std::clamp(value, -24.0f, 24.0f);
    else if (param == spec::ParamId::notch_filter_reso)
        resonance_ = std::clamp(value, 0.0f, 1.0f);
}

void NotchFilterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    const double hz = std::clamp(440.0 * std::exp2(((60.0 + static_cast<double>(pitch_)) - 69.0) / 12.0),
                                 20.0, sampleRate_ * 0.45);
    const double q = 0.5 + static_cast<double>(resonance_) * 19.5;
    const double w0 = kTwoPi * hz / sampleRate_;
    const double cw = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double a0 = 1.0 + alpha;
    const double b0 = 1.0 / a0;
    const double b1 = -2.0 * cw / a0;
    const double b2 = b0;
    const double a1 = -2.0 * cw / a0;
    const double a2 = (1.0 - alpha) / a0;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        auto& memory = state_[voice];
        double x1 = memory[0];
        double x2 = memory[1];
        double y1 = memory[2];
        double y2 = memory[3];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double x = static_cast<double>(readInput(inputs, 0, voice, i));
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(y));
        }
        memory[0] = x1;
        memory[1] = x2;
        memory[2] = y1;
        memory[3] = y2;
    }
}

// -------------------------------------------------------------- Pink noise ---

void PinkNoiseModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void PinkNoiseModule::reset() noexcept
{
    rows_.fill(0.0f);
    step_ = 0;
}

void PinkNoiseModule::setParam(spec::ParamId, float) noexcept
{
}

void PinkNoiseModule::process(const ProcessContext& ctx, const PortBus*, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    outputs[0].activeChannels = 1;

    constexpr double kScale = 1.0 / static_cast<double>(kOctaves + 1);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        // Voss-McCartney: una fila distinta por muestra, en cadencia potencia de dos.
        ++step_;
        std::uint32_t branch = step_;
        int row = 0;
        while (row < kOctaves - 1 && (branch & 1u) == 0u)
        {
            branch >>= 1;
            ++row;
        }
        rows_[static_cast<std::size_t>(row)] = static_cast<float>(whiteFrom(seed_));

        double sum = whiteFrom(seed_);
        for (const float value : rows_) sum += static_cast<double>(value);
        outputs[0].data[0][i] = PortBus::sanitizeSample(static_cast<float>(sum * kScale));
    }
}

// --------------------------------------------------------------- LFSR burst ---

void LfsrBurstModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void LfsrBurstModule::reset() noexcept
{
    state_.fill(0u);
    count_.fill(0);
    prevTrigger_.fill(0.0f);
}

void LfsrBurstModule::setParam(spec::ParamId, float) noexcept
{
}

void LfsrBurstModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        std::uint32_t state = state_[voice];
        std::int32_t count = count_[voice];
        float previous = prevTrigger_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trigger = readInput(inputs, 0, voice, i);
            if (trigger > 0.0f && previous <= 0.0f)
            {
                state = 1u;
                count = kLfsrBurstSamples;
            }
            previous = trigger;

            float out = 0.0f;
            if (count > 0)
            {
                --count;
                if ((state & 1u) != 0u)
                {
                    state = (state >> 1) ^ kLfsrPolynomial;
                    out = 1.0f;
                }
                else
                {
                    state = state >> 1;
                    out = 0.0f;
                }
            }
            outputs[0].data[voice][i] = out;
        }
        state_[voice] = state;
        count_[voice] = count;
        prevTrigger_[voice] = previous;
    }
}

// --------------------------------------------------------------- Gate delay ---

} // namespace abd::axmod::dsp
