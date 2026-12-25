#include "Modules/Wave9Modules.h"
#include "Modules/Wave9Helpers.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
using namespace wave9_detail;

void NimbusGranularModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    bufferSize_ = std::clamp(static_cast<int>(sampleRate_ * 2.0), 1024, kMaxBufferSamples);
    reset();
}

void NimbusGranularModule::reset() noexcept
{
    ringL_.fill(0.0f);
    ringR_.fill(0.0f);
    grains_.fill(Grain{});
    writePos_ = 0;
    nextGrainIndex_ = 0;
    spawnCounter_ = 0;
}

void NimbusGranularModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::nimbus_granular_grain_size: grainSize_ = v; break;
        case spec::ParamId::nimbus_granular_density: density_ = v; break;
        case spec::ParamId::nimbus_granular_feedback: feedback_ = v; break;
        case spec::ParamId::nimbus_granular_pitch: pitch_ = v; break;
        case spec::ParamId::nimbus_granular_mix: mix_ = v; break;
        default: break;
    }
}

void NimbusGranularModule::spawnGrain() noexcept
{
    const float grainDuration = 0.02f + grainSize_ * 0.18f;
    int grainLength = static_cast<int>(sampleRate_ * grainDuration);
    grainLength = std::clamp(grainLength, 16, bufferSize_ / 2);

    Grain& grain = grains_[static_cast<std::size_t>(nextGrainIndex_)];
    grain.active = true;
    grain.readPos = static_cast<float>((writePos_ - grainLength + bufferSize_ * 2) % bufferSize_);
    grain.length = grainLength;
    grain.age = 0;
    grain.pitchRatio = std::pow(2.0f, (pitch_ - 0.5f) * 2.0f);
    grain.pan = 0.2f + 0.6f * (static_cast<float>(nextGrainIndex_ % 3) * 0.5f);
    grain.gain = 0.5f + 0.5f * density_;

    nextGrainIndex_ = (nextGrainIndex_ + 1) % kMaxGrains;
}

void NimbusGranularModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    if (bufferSize_ < 32)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
            const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;
            outputs[0].data[0][i] = inL;
            outputs[1].data[0][i] = inR;
            outputs[2].data[0][i] = inL;
            outputs[3].data[0][i] = inR;
        }
        return;
    }

    const int maxGrainCount = 1 + static_cast<int>(density_ * 7.0f);
    const float spawnRate = 0.3f + density_ * 0.7f;
    int samplesPerGrain = static_cast<int>(sampleRate_ / (spawnRate * 4.0f + 1.0f));
    samplesPerGrain = std::max(samplesPerGrain, 16);
    const float invMaxGrains = 1.0f / static_cast<float>(maxGrainCount);
    const float feedback = feedback_ * 0.4f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = inputs ? sanitize(inputs[0].data[0][i]) : 0.0f;
        const float inR = inputs ? sanitize(inputs[1].data[0][i]) : 0.0f;

        ringL_[static_cast<std::size_t>(writePos_)] = inL;
        ringR_[static_cast<std::size_t>(writePos_)] = inR;

        if (++spawnCounter_ >= samplesPerGrain)
        {
            spawnCounter_ = 0;
            int activeCount = 0;
            for (const Grain& grain : grains_)
                if (grain.active) ++activeCount;
            if (activeCount < maxGrainCount) spawnGrain();
        }

        float wetL = 0.0f;
        float wetR = 0.0f;
        for (Grain& grain : grains_)
        {
            if (!grain.active) continue;

            const int index = static_cast<int>(grain.readPos) % bufferSize_;
            const int next = (index + 1) % bufferSize_;
            const float fraction = grain.readPos - static_cast<float>(index);
            const float sampleL = ringL_[static_cast<std::size_t>(index)] * (1.0f - fraction)
                                + ringL_[static_cast<std::size_t>(next)] * fraction;
            const float sampleR = ringR_[static_cast<std::size_t>(index)] * (1.0f - fraction)
                                + ringR_[static_cast<std::size_t>(next)] * fraction;

            const float progress = static_cast<float>(grain.age) / static_cast<float>(grain.length);
            const float envelope = 0.5f * (1.0f + std::cos(kPi * progress));
            const float grainGain = envelope * grain.gain;
            const float panL = std::cos(0.5f * kPi * (1.0f - grain.pan));
            const float panR = std::sin(0.5f * kPi * (1.0f - grain.pan));

            wetL += sampleL * grainGain * panL;
            wetR += sampleR * grainGain * panR;

            grain.readPos += grain.pitchRatio;
            ++grain.age;
            if (grain.age >= grain.length) grain.active = false;
        }

        wetL *= invMaxGrains;
        wetR *= invMaxGrains;

        ringL_[static_cast<std::size_t>(writePos_)] = std::tanh(ringL_[static_cast<std::size_t>(writePos_)] + wetL * feedback);
        ringR_[static_cast<std::size_t>(writePos_)] = std::tanh(ringR_[static_cast<std::size_t>(writePos_)] + wetR * feedback);
        writePos_ = (writePos_ + 1) % bufferSize_;

        outputs[0].data[0][i] = sanitize(inL * (1.0f - mix_) + wetL * mix_);
        outputs[1].data[0][i] = sanitize(inR * (1.0f - mix_) + wetR * mix_);
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

void ResonatorModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    core_.prepare(sampleRate);
}

void ResonatorModule::reset() noexcept
{
    core_.reset();
}

void ResonatorModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::resonator_mix: core_.setParameter(0, v); break;
        case spec::ParamId::resonator_frequency: core_.setParameter(1, v); break;
        case spec::ParamId::resonator_resonance: core_.setParameter(2, v); break;
        case spec::ParamId::resonator_damping: core_.setParameter(3, v); break;
        case spec::ParamId::resonator_mode: core_.setParameter(4, v); break;
        default: break;
    }
}

void ResonatorModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    outputs[2].activeChannels = 1;
    outputs[3].activeChannels = 1;

    core_.process(inputs ? inputs[0].data[0] : nullptr,
                  inputs ? inputs[1].data[0] : nullptr,
                  outputs[0].data[0],
                  outputs[1].data[0],
                  static_cast<int>(n));
    for (std::uint32_t i = 0; i < n; ++i)
    {
        outputs[2].data[0][i] = outputs[0].data[0][i];
        outputs[3].data[0][i] = outputs[1].data[0][i];
    }
}

} // namespace abd::axmod::dsp
