#include "Modules/Wave25Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave25Helpers.h"

namespace abd::axmod::dsp {
using namespace wave25modules_detail;

void StereoWidthModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void StereoWidthModule::reset() noexcept { sideLow_ = 0.0f; }

void StereoWidthModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::stereo_width_width: width_ = std::clamp(value, 0.0f, 2.0f); break;
        case spec::ParamId::stereo_width_bass_mono: bassMono_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::stereo_width_level: level_ = std::clamp(value, 0.0f, 2.0f); break;
        default: break;
    }
}

void StereoWidthModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setStereoActive(outputs);

    const float sr = static_cast<float>(sampleRate_);
    const float bassCoefficient = std::clamp(1.0f - std::exp(-kTwoPi * 120.0f / sr), 0.0001f, 1.0f);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float left = readInput(inputs, 0, 0, i);
        const float right = readInput(inputs, 1, 0, i);
        const float mid = (left + right) * 0.5f;
        float side = (left - right) * 0.5f;

        // Los graves se pliegan al centro restando su componente lateral.
        sideLow_ += (side - sideLow_) * bassCoefficient;
        side -= sideLow_ * bassMono_;

        const float widthCv = readInput(inputs, 2, 0, i);
        side *= std::clamp(width_ + widthCv, 0.0f, 2.0f);

        outputs[0].data[0][i] = PortBus::sanitizeSample((mid + side) * level_);
        outputs[1].data[0][i] = PortBus::sanitizeSample((mid - side) * level_);
    }
}

// ── ping_pong_delay ──────────────────────────────────────────────────────

void PingPongDelayModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void PingPongDelayModule::reset() noexcept
{
    lineL_.fill(0.0f);
    lineR_.fill(0.0f);
    write_ = 0;
    dampL_ = 0.0f;
    dampR_ = 0.0f;
}

void PingPongDelayModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::ping_pong_delay_time: time_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ping_pong_delay_feedback: feedback_ = std::clamp(value, 0.0f, 0.95f); break;
        case spec::ParamId::ping_pong_delay_mix: mix_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::ping_pong_delay_tone: tone_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

float PingPongDelayModule::readTap(const std::array<float, kMaxDelay>& line, float delaySamples) const noexcept
{
    float position = static_cast<float>(write_) - delaySamples;
    while (position < 0.0f) position += static_cast<float>(kMaxDelay);
    while (position >= static_cast<float>(kMaxDelay)) position -= static_cast<float>(kMaxDelay);

    const std::uint32_t index0 = static_cast<std::uint32_t>(position);
    const std::uint32_t index1 = (index0 + 1u) % kMaxDelay;
    const float fraction = position - static_cast<float>(index0);
    return line[index0] * (1.0f - fraction) + line[index1] * fraction;
}

void PingPongDelayModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setStereoActive(outputs);

    const float sr = static_cast<float>(sampleRate_);
    const float minDelay = std::max(2.0f, sr * 0.005f);
    const float maxDelay = static_cast<float>(kMaxDelay) - 3.0f;
    const float delaySamples = minDelay + (maxDelay - minDelay) * time_;
    const float feedback = std::min(0.95f, feedback_);
    const float dampCoefficient = 0.05f + 0.9f * tone_;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float dryL = readInput(inputs, 0, 0, i);
        const float dryR = readInput(inputs, 1, 0, i);
        const float tapL = readTap(lineL_, delaySamples);
        const float tapR = readTap(lineR_, delaySamples);

        // Realimentacion cruzada: la cola rebota de un canal al otro.
        dampL_ += (dryL + tapR * feedback - dampL_) * dampCoefficient;
        dampR_ += (dryR + tapL * feedback - dampR_) * dampCoefficient;

        lineL_[write_] = PortBus::sanitizeSample(dampL_);
        lineR_[write_] = PortBus::sanitizeSample(dampR_);
        write_ = (write_ + 1u) % kMaxDelay;

        outputs[0].data[0][i] = PortBus::sanitizeSample(dryL * (1.0f - mix_) + tapL * mix_);
        outputs[1].data[0][i] = PortBus::sanitizeSample(dryR * (1.0f - mix_) + tapR * mix_);
    }
}

// ── octave_switch ────────────────────────────────────────────────────────

void OctaveSwitchModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void OctaveSwitchModule::reset() noexcept
{
    current_ = 0.0f;
    primed_ = false;
}

void OctaveSwitchModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::octave_switch_up: up_ = std::clamp(static_cast<int>(value + 0.5f), 0, 3); break;
        case spec::ParamId::octave_switch_down: down_ = std::clamp(static_cast<int>(value + 0.5f), 0, 3); break;
        case spec::ParamId::octave_switch_smooth: smooth_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void OctaveSwitchModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 1, 1);

    const float offset = static_cast<float>(up_ - down_);
    const float coefficient = smooth_ <= 0.0f
        ? 0.0f
        : decayCoefficient(0.0005f + 0.25f * smooth_, sampleRate_);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        // El CV de desplazamiento se cuantiza a octavas enteras.
        const float shift = std::round(readInput(inputs, 1, 0, i));
        const float target = std::clamp(readInput(inputs, 0, 0, i) + offset + shift, -10.0f, 10.0f);

        if (!primed_)
        {
            current_ = target;
            primed_ = true;
        }
        else
        {
            current_ = target + (current_ - target) * coefficient;
        }
        outputs[0].data[0][i] = PortBus::sanitizeSample(current_);
    }
}

} // namespace abd::axmod::dsp
