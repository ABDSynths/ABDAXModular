#include "Modules/Wave23Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave23Helpers.h"

namespace abd::axmod::dsp {
using namespace wave23modules_detail;

void EuclideanSeqModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void EuclideanSeqModule::reset() noexcept
{
    step_ = static_cast<std::uint32_t>(steps_) - 1u;
    prevClock_ = false;
    prevReset_ = false;
    prevHit_ = false;
    buildEuclid(steps_, pulses_, pattern_);
}

void EuclideanSeqModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::euclidean_seq_steps:
            steps_ = std::clamp(static_cast<int>(std::lround(value)), 1, 16);
            if (static_cast<int>(step_) >= steps_) step_ = 0;
            buildEuclid(steps_, pulses_, pattern_);
            break;
        case spec::ParamId::euclidean_seq_pulses:
            pulses_ = std::clamp(static_cast<int>(std::lround(value)), 0, 16);
            buildEuclid(steps_, pulses_, pattern_);
            break;
        case spec::ParamId::euclidean_seq_rotation:
            rotation_ = std::clamp(static_cast<int>(std::lround(value)), 0, 15);
            break;
        default:
            break;
    }
}

void EuclideanSeqModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const bool clockNow = isHigh(readInput(inputs, 0, 0, i));
        const bool resetNow = isHigh(readInput(inputs, 1, 0, i));

        if (resetNow && !prevReset_) step_ = static_cast<std::uint32_t>(steps_) - 1u;
        else if (clockNow && !prevClock_) step_ = (step_ + 1u) % static_cast<std::uint32_t>(steps_);

        const int index = (static_cast<int>(step_) + rotation_) % std::max(1, steps_);
        const bool hit = pattern_[static_cast<std::size_t>(index)];
        const bool accent = hit && !prevHit_;

        outputs[0].data[0][i] = hit ? 1.0f : 0.0f;
        outputs[1].data[0][i] = accent ? 1.0f : 0.0f;

        prevHit_ = hit;
        prevClock_ = clockNow;
        prevReset_ = resetNow;
    }
}

// ---------------------------------------------------------------- Turing seq ---

void TuringSeqModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void TuringSeqModule::reset() noexcept
{
    reg_ = 0xACE1u;
    rng_ = 0x9E3779B9u;
    prevClock_ = false;
    cv_ = 0.0f;
    pulse_ = 0.0f;
}

void TuringSeqModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::turing_seq_prob: prob_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::turing_seq_length: length_ = std::clamp(static_cast<int>(std::lround(value)), 2, 16); break;
        case spec::ParamId::turing_seq_scale: scale_ = std::clamp(static_cast<int>(std::lround(value)), 0, 3); break;
        case spec::ParamId::turing_seq_range: range_ = std::clamp(static_cast<int>(std::lround(value)), 1, 4); break;
        default: break;
    }
}

void TuringSeqModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    static constexpr std::array<std::uint16_t, 4> kScaleMasks{0x0FFFu, 0x0AB5u, 0x05ADu, 0x0295u};

    const std::uint32_t n = blockSamples(ctx);
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    const int bits = std::clamp(length_, 2, 16);
    const std::uint32_t mask = (1u << bits) - 1u;
    const float span = static_cast<float>(range_ * 12);
    reg_ &= mask;
    pulse_ = 0.0f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const bool clockNow = isHigh(readInput(inputs, 0, 0, i));
        if (clockNow && !prevClock_)
        {
            const std::uint32_t feedback = (reg_ >> (bits - 1)) & 1u;
            const float probability = std::clamp(prob_ + readInput(inputs, 1, 0, i), 0.0f, 1.0f);
            const std::uint32_t newBit = (nextFloat(rng_) < probability) ? (feedback ^ 1u) : feedback;
            reg_ = ((reg_ << 1) | newBit) & mask;

            const float fraction = static_cast<float>(reg_) / static_cast<float>((1u << bits) - 1u);
            int semis = static_cast<int>(std::lround(fraction * span));
            const std::uint16_t scaleMask = kScaleMasks[static_cast<std::size_t>(scale_)];
            const int note = ((semis % 12) + 12) % 12;
            for (int k = 0; k < 12; ++k)
            {
                const int candidate = (note + k) % 12;
                if ((scaleMask & (1u << candidate)) != 0u)
                {
                    semis += k;
                    break;
                }
            }
            cv_ = static_cast<float>(semis) / 12.0f;
            pulse_ = 1.0f;
        }

        outputs[0].data[0][i] = cv_;
        outputs[1].data[0][i] = pulse_;
        prevClock_ = clockNow;
    }
}

// -------------------------------------------------------------- Bernoulli gate ---

void BernoulliGateModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void BernoulliGateModule::reset() noexcept
{
    rng_ = 0x2545F491u;
    prevTrig_ = false;
    outA_ = 0.0f;
    outB_ = 0.0f;
}

void BernoulliGateModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::bernoulli_gate_prob) prob_ = std::clamp(value, 0.0f, 1.0f);
}

void BernoulliGateModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const bool trigNow = isHigh(readInput(inputs, 0, 0, i));
        if (trigNow && !prevTrig_)
        {
            const float probability = std::clamp(prob_ + readInput(inputs, 1, 0, i), 0.0f, 1.0f);
            const bool toA = nextFloat(rng_) < probability;
            outA_ = toA ? 1.0f : 0.0f;
            outB_ = toA ? 0.0f : 1.0f;
        }

        outputs[0].data[0][i] = outA_;
        outputs[1].data[0][i] = outB_;
        outA_ = 0.0f;
        outB_ = 0.0f;
        prevTrig_ = trigNow;
    }
}

// ------------------------------------------------------------------ Chaos LFO ---

} // namespace abd::axmod::dsp
