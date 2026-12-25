#include "Modules/Wave26KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave26Helpers.h"

namespace abd::axmod::dsp {
using namespace wave26ksolotimodules_detail;

void TriggeredBufferModule::prepare(double, std::uint32_t) noexcept
{
    reset();
}

void TriggeredBufferModule::reset() noexcept
{
    for (std::uint32_t v = 0; v < kMaxPolyVoices; ++v)
    {
        pos_[v] = 0;
        lastTrigger_[v] = 0.0f;
        valOut_[v] = 0.0f;
        valTarget_[v] = 0.0f;
        accu_[v] = 0.0f;
        sampleCount_[v] = 0;
        buffer_[v].fill(0.0f);
    }
}

void TriggeredBufferModule::setParam(spec::ParamId, float) noexcept {}

void TriggeredBufferModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        std::uint32_t pos = pos_[voice];
        float lastTrigger = lastTrigger_[voice];
        float valOut = valOut_[voice];
        float valTarget = valTarget_[voice];
        float accu = accu_[voice];
        std::uint32_t count = sampleCount_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i);
            const float trigger = readInput(inputs, 1, voice, i);
            if (trigger > 0.0f && lastTrigger <= 0.0f)
            {
                pos = (pos + 1) & kMask;
                valTarget = buffer_[voice][(pos + 1) & kMask];
                const float stored = (count > 0) ? (accu / static_cast<float>(count)) : 0.0f;
                buffer_[voice][pos] = stored;
                accu = 0.0f;
                count = 0;
            }
            lastTrigger = trigger;
            accu += in;
            ++count;
            valOut = (valOut + valOut + valOut + valTarget) * 0.25f;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(valOut);
        }

        pos_[voice] = pos;
        lastTrigger_[voice] = lastTrigger;
        valOut_[voice] = valOut;
        valTarget_[voice] = valTarget;
        accu_[voice] = accu;
        sampleCount_[voice] = count;
    }
}

// ----------------------------------------------------------- PPQ resolution ---

void Ppq2ResolutionModule::prepare(double, std::uint32_t) noexcept { reset(); }
void Ppq2ResolutionModule::reset() noexcept {}
void Ppq2ResolutionModule::setParam(spec::ParamId, float) noexcept {}

void Ppq2ResolutionModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        int ppq = static_cast<int>(readInput(inputs, 0, voice, 0));
        int quant = static_cast<int>(readInput(inputs, 1, voice, 0));
        if (quant < 0) quant = 0;

        int p = (ppq >= 0) ? (ppq / 48) : -((48 - ppq) / 48);
        int a = ppq - (p * 48);
        auto div = [a](int d) {
            if (a >= 0) return a / d;
            return -((d - a) / d);
        };

        int r = div(2), r1 = div(3), r2 = div(4), r3 = div(6), r4 = div(8);
        int r5 = div(9), r6 = div(12), r7 = div(15), r8 = div(18);
        int r9 = div(21), r10 = div(24);

        int dec = a;
        switch (quant)
        {
            case 0: dec = a; break;
            case 1: dec = r; break;
            case 2: dec = r1; break;
            case 3: dec = r2; break;
            case 4: dec = r3; break;
            case 5: dec = r4; break;
            case 6: dec = r5; break;
            case 7: dec = r6; break;
            case 8: dec = r7; break;
            case 9: dec = r8; break;
            case 10: dec = r9; break;
            case 11: dec = r10; break;
            default: dec = a; break;
        }

        const bool gate = (dec == 0 || dec == 2 || dec == 4 || dec == 6 || dec == 8 ||
                           dec == 10 || dec == 12 || dec == 14 || dec == 16 || dec == 18 ||
                           dec == 20 || dec == 22 || dec == 24 || dec == 26 || dec == 28 ||
                           dec == 30 || dec == 32 || dec == 34 || dec == 36 || dec == 38 ||
                           dec == 40 || dec == 42 || dec == 44 || dec == 46);
        const float value = gate ? 1.0f : 0.0f;
        for (std::uint32_t i = 0; i < n; ++i)
            outputs[0].data[voice][i] = value;
    }
}

// ------------------------------------------------------------- AHD delayed ---

void AhdDelayedModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void AhdDelayedModule::reset() noexcept
{
    value_.fill(0.0f);
    delayAcc_.fill(0.0f);
    triggered_.fill(false);
}

void AhdDelayedModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::ahd_delayed_delay: delay_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ahd_delayed_a: attack_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ahd_delayed_d: decay_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void AhdDelayedModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);

    const float delayInc = 1.0f / (1.0f + delay_ * 2000.0f);
    const float attackRate = 1.0f / (1.0f + attack_ * 500.0f);
    const float decayOnRelease = 1.0f - (1.0f / (1.0f + decay_ * 2000.0f));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float value = value_[voice];
        float delayAcc = delayAcc_[voice];
        bool triggered = triggered_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = readInput(inputs, 0, voice, i);
            const bool high = gate > 0.5f;
            if (high)
            {
                if (!triggered)
                {
                    triggered = true;
                    delayAcc = 0.0f;
                    value = 0.0f;
                }
                if (delayAcc < 1.0f)
                {
                    delayAcc += delayInc;
                    value *= decayOnRelease;
                }
                else
                {
                    value += (1.0f - value) * attackRate;
                    if (value > 1.0f) value = 1.0f;
                }
            }
            else
            {
                triggered = false;
                delayAcc = 0.0f;
                value *= decayOnRelease;
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(value);
        }

        value_[voice] = value;
        delayAcc_[voice] = delayAcc;
        triggered_[voice] = triggered;
    }
}

// ---------------------------------------------------------- Dual multi wave ---

} // namespace abd::axmod::dsp
