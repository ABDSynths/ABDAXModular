#include "Modules/Wave34MutableModules.h"
#include "Modules/Wave34Helpers.h"

namespace abd::axmod::dsp {
using namespace wave34_detail;

void MiEdgesModule::prepare(double sampleRate, std::uint32_t) noexcept { sampleRate_ = sampleRate > 1000.0 ? static_cast<float>(sampleRate) : 48000.0f; reset(); }
void MiEdgesModule::reset() noexcept
{
    voices_.fill(Voice{}); for (auto& voice : voices_) for (auto& chip : voice.chip) { chip.pw = 0.5f; chip.lfsr = 1u; }
}

void MiEdgesModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = clean(value);
    switch (param)
    {
        case spec::ParamId::mi_edges_pw_1: pw1_ = clamp01(v); break;
        case spec::ParamId::mi_edges_pw_2: pw2_ = clamp01(v); break;
        case spec::ParamId::mi_edges_tri_bits: triBits_ = std::clamp(v, 1.0f, 4.0f); break;
        case spec::ParamId::mi_edges_lfsr_mode: lfsrMode_ = clamp01(v); break;
        case spec::ParamId::mi_edges_level_1: levels_[0] = clamp01(v); break;
        case spec::ParamId::mi_edges_level_2: levels_[1] = clamp01(v); break;
        case spec::ParamId::mi_edges_level_3: levels_[2] = clamp01(v); break;
        case spec::ParamId::mi_edges_level_4: levels_[3] = clamp01(v); break;
        default: break;
    }
}

void MiEdgesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx); const std::uint32_t channels = polyVoiceCount(inputs, 4); setOutputChannels(outputs, 2, channels);
    const float dt = 1.0f / sampleRate_; const int triBits = std::clamp(static_cast<int>(std::lround(triBits_)), 1, 4); const bool shortPeriod15 = lfsrMode_ < 0.5f;

    for (std::uint32_t voiceIndex = 0; voiceIndex < channels; ++voiceIndex)
    {
        Voice& voice = voices_[voiceIndex];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            float mixed = 0.0f; float individualSum = 0.0f; const float rootPitch = readInput(inputs, 0, voiceIndex, i);
            for (int chipIndex = 0; chipIndex < kChiptuneVoices; ++chipIndex)
            {
                Chiptune& chip = voice.chip[chipIndex]; const auto port = static_cast<std::uint16_t>(chipIndex); const bool connected = inputs != nullptr && inputs[port].activeChannels > 0;
                float pitch = rootPitch; if (chipIndex > 0) pitch = connected ? readInput(inputs, port, voiceIndex, i) : rootPitch; pitch = clampSigned(pitch, 8.0f);
                chip.pw = chipIndex == 0 ? pw1_ : (chipIndex == 1 ? pw2_ : 0.5f); const float freq = pitchFrequency(pitch, 0.0f, sampleRate_); const float phaseInc = freq * dt; const bool phaseWrapped = chip.phase + phaseInc >= 1.0f;
                chip.phase += phaseInc; chip.phase -= std::floor(chip.phase); float value = 0.0f;
                if (chipIndex == 0 || chipIndex == 1) value = chip.phase < chip.pw ? 1.0f : -1.0f;
                else if (chipIndex == 2)
                {
                    const float tri = chip.phase < 0.5f ? chip.phase * 4.0f - 1.0f : 3.0f - chip.phase * 4.0f; value = quantizeSignedBits(tri, triBits); // quantized triangle; tri_bits 1..4
                }
                else if (phaseWrapped) // short-period LFSR noise; no generated tables
                {
                    if (shortPeriod15)
                    {
                        const std::uint32_t bit = (chip.lfsr ^ (chip.lfsr >> 1)) & 1u; chip.lfsr = ((chip.lfsr >> 1) | (bit << 3)) & 0xFu; if (chip.lfsr == 0) chip.lfsr = 1u;
                    }
                    else
                    {
                        const std::uint32_t bit = (chip.lfsr ^ (chip.lfsr >> 3) ^ (chip.lfsr >> 4) ^ (chip.lfsr >> 5)) & 1u; chip.lfsr = ((chip.lfsr >> 1) | (bit << 7)) & 0xFFu; if (chip.lfsr == 0) chip.lfsr = 1u;
                    }
                }
                if (chipIndex == 3) value = (chip.lfsr & 1u) ? 1.0f : -1.0f;
                value = quantizeSigned8(value); const float out = clampSigned(value * levels_[chipIndex], 1.0f); mixed += out * 0.25f; individualSum += out;
            }
            outputs[0].data[voiceIndex][i] = safeOutput(mixed); outputs[1].data[voiceIndex][i] = safeOutput(individualSum * 0.25f + mixed * 0.5f);
        }
    }
}


void MiPeaksModule::prepare(double sampleRate, std::uint32_t) noexcept { sampleRate_ = sampleRate > 1000.0 ? static_cast<float>(sampleRate) : 48000.0f; reset(); }
void MiPeaksModule::reset() noexcept { voices_.fill(Voice{}); }

void MiPeaksModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = clean(value);
    switch (param)
    {
        case spec::ParamId::mi_peaks_mode: mode_ = choice(v, 3); break;
        case spec::ParamId::mi_peaks_p1_a: p1a_ = clamp01(v); break;
        case spec::ParamId::mi_peaks_p1_b: p1b_ = clamp01(v); break;
        case spec::ParamId::mi_peaks_p2_a: p2a_ = clamp01(v); break;
        case spec::ParamId::mi_peaks_p2_b: p2b_ = clamp01(v); break;
        default: break;
    }
}

void MiPeaksModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx); const std::uint32_t channels = polyVoiceCount(inputs, 2); setOutputChannels(outputs, 2, channels); const float dt = 1.0f / sampleRate_;
    for (std::uint32_t voiceIndex = 0; voiceIndex < channels; ++voiceIndex)
    {
        Voice& voice = voices_[voiceIndex];
        for (int outIndex = 0; outIndex < 2; ++outIndex)
        {
            Processor& proc = voice.procs[outIndex]; const float pA = outIndex == 0 ? p1a_ : p2a_; const float pB = outIndex == 0 ? p1b_ : p2b_; const auto trigPort = static_cast<std::uint16_t>(outIndex);
            for (std::uint32_t i = 0; i < n; ++i)
            {
                const bool trig = readInput(inputs, trigPort, voiceIndex, i) > 0.5f; const bool rising = trig && !proc.prevTrig; proc.prevTrig = trig; float out = 0.0f;
                if (mode_ == 1 || mode_ == 2) // LFO / Tap LFO
                {
                    const float rateHz = mode_ == 2 ? (0.1f + pA * 20.0f) : (0.03f + pA * 30.0f); proc.phase += rateHz * dt; proc.phase -= std::floor(proc.phase); if (mode_ == 2 && rising) proc.phase = 0.0f;
                    const float shape = clamp01(pB); const float sine = std::sin(kTwoPi * proc.phase); const float square = proc.phase < 0.5f ? 1.0f : -1.0f; const float saw = proc.phase * 2.0f - 1.0f; const float tri = proc.phase < 0.5f ? proc.phase * 4.0f - 1.0f : 3.0f - proc.phase * 4.0f;
                    out = sine * (1.0f - shape) + square * shape * 0.35f + saw * shape * 0.25f + tri * shape * 0.25f;
                }
                else if (mode_ == 3) // Drum
                {
                    if (rising) { proc.drumEnv = 1.0f; proc.drumPhase = 0.0f; } proc.drumEnv *= std::exp(-dt / (0.03f + pB * 0.35f)); const float startFreq = 60.0f + pA * 240.0f; const float endFreq = startFreq * 0.35f; const float freq = endFreq + (startFreq - endFreq) * proc.drumEnv; proc.drumPhase += freq * dt; proc.drumPhase -= std::floor(proc.drumPhase); out = clampSigned(std::sin(kTwoPi * proc.drumPhase) * proc.drumEnv + (1.0f - proc.drumEnv) * 0.0f, 1.0f);
                }
                else // Envelope
                {
                    const float target = trig ? 1.0f : 0.0f; const float attack = 0.001f + pA * 1.0f; const float release = 0.002f + pB * 2.0f; proc.env += secToCoeff(target > proc.env ? attack : release, sampleRate_) * (target - proc.env); proc.env = clamp01(proc.env); out = proc.env;
                }
                outputs[outIndex].data[voiceIndex][i] = safeOutput(out);
            }
        }
    }
}

} // namespace abd::axmod::dsp
