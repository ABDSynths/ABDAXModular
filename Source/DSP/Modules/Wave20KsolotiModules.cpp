#include "Modules/Wave20KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave20Helpers.h"

namespace abd::axmod::dsp {
using namespace wave20ksolotimodules_detail;

void GateAndModule::prepare(double, std::uint32_t) noexcept { reset(); }
void GateAndModule::reset() noexcept {}
void GateAndModule::setParam(spec::ParamId, float) noexcept {}

void GateAndModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool both = isHigh(readInput(inputs, 0, voice, i)) && isHigh(readInput(inputs, 1, voice, i));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(both ? 1.0f : 0.0f);
        }
    }
}

// ------------------------------------------------------------------ XOR gate ---

void GateXorModule::prepare(double, std::uint32_t) noexcept { reset(); }
void GateXorModule::reset() noexcept {}
void GateXorModule::setParam(spec::ParamId, float) noexcept {}

void GateXorModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    outputs[0].activeChannels = channels;
    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool only = isHigh(readInput(inputs, 0, voice, i)) != isHigh(readInput(inputs, 1, voice, i));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(only ? 1.0f : 0.0f);
        }
    }
}

// ------------------------------------------------------------ Toggle flip-flop ---

void ToggleFfModule::prepare(double, std::uint32_t) noexcept { reset(); }

void ToggleFfModule::reset() noexcept
{
    state_.fill(0.0f);
    prevTrig_.fill(0.0f);
}

void ToggleFfModule::setParam(spec::ParamId, float) noexcept {}

void ToggleFfModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float state = state_[voice];
        float prevTrig = prevTrig_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trig = readInput(inputs, 0, voice, i);
            // RESET y SET mandan sobre el pulso de Toggle, en ese orden.
            if (isHigh(readInput(inputs, 2, voice, i))) state = 0.0f;
            else if (isHigh(readInput(inputs, 1, voice, i))) state = 1.0f;
            else if (isHigh(trig) && !isHigh(prevTrig)) state = 1.0f - state;
            prevTrig = trig;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(state);
        }
        state_[voice] = state;
        prevTrig_[voice] = prevTrig;
    }
}

// -------------------------------------------------------------------- Impulse ---

void ImpulseModule::prepare(double, std::uint32_t) noexcept { reset(); }
void ImpulseModule::reset() noexcept { prevTrig_.fill(0.0f); }
void ImpulseModule::setParam(spec::ParamId, float) noexcept {}

void ImpulseModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float prevTrig = prevTrig_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trig = readInput(inputs, 0, voice, i);
            const bool pulse = isHigh(trig) && !isHigh(prevTrig);
            prevTrig = trig;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(pulse ? 1.0f : 0.0f);
        }
        prevTrig_[voice] = prevTrig;
    }
}

// ----------------------------------------------------------------- AD envelope ---

void EnvAdModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void EnvAdModule::reset() noexcept
{
    value_.fill(0.0f);
    prevTrig_.fill(0.0f);
    attacking_.fill(false);
}

void EnvAdModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::env_ad_attack: attack_ = std::clamp(value, 0.001f, 10.0f); break;
        case spec::ParamId::env_ad_decay: decay_ = std::clamp(value, 0.001f, 10.0f); break;
        default: break;
    }
}

void EnvAdModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = channels;

    // La subida es lineal; la caida, exponencial, como el objeto original.
    const float attackStep = static_cast<float>(1.0 / (std::max(0.001f, attack_) * sampleRate_));
    const float decayCoef = static_cast<float>(timeCoef(decay_, sampleRate_));

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        float value = value_[voice];
        float prevTrig = prevTrig_[voice];
        bool attacking = attacking_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trig = readInput(inputs, 0, voice, i);
            if (isHigh(trig) && !isHigh(prevTrig)) attacking = true;
            prevTrig = trig;

            if (attacking)
            {
                value += attackStep;
                if (value >= 1.0f)
                {
                    value = 1.0f;
                    attacking = false;
                }
            }
            else
            {
                value += (0.0f - value) * decayCoef;
                if (value < 0.0005f) value = 0.0f;
            }

            outputs[0].data[voice][i] = PortBus::sanitizeSample(value);
        }

        value_[voice] = value;
        prevTrig_[voice] = prevTrig;
        attacking_[voice] = attacking;
    }
}

// ------------------------------------------------------- Two-stage function gen ---

} // namespace abd::axmod::dsp
