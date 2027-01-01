#include "Modules/Sys8Modules.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

namespace {
constexpr float kC4Hz = 261.6255653f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float readPort(const PortBus* inputs, int portIdx, std::uint32_t ch, std::uint32_t i) noexcept
{
    if (!inputs) return 0.0f;
    const auto& bus = inputs[portIdx];
    const std::uint32_t srcCh = (bus.activeChannels > 1 && ch < bus.activeChannels) ? ch : 0u;
    return PortBus::sanitizeSample(bus.data[srcCh][i]);
}
} // namespace

void Sys8LfoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    voice_.prepare(sampleRate);
    reset();
}

void Sys8LfoModule::reset() noexcept
{
    voice_.reset();
    voice_.rng = 0x13579BDFu;
    prevSync_ = 0.0f;
}

void Sys8LfoModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_lfo_rate: rate01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_lfo_fade: fade01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_lfo_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_lfo_variation: variation_ = std::clamp(static_cast<int>(std::lround(value)), 1, 3); break;
        case spec::ParamId::sys8_lfo_key_trig: keyTrig_ = (value >= 0.5f); break;
        case spec::ParamId::sys8_lfo_trig_env: trigEnv_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys8LfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    setOutputChannels(outputs, 1, 1);

    abd::abdrsys8::plugin::Sys8Patch p{};
    p.lfoWave = wave_;
    p.lfoVar = variation_;
    p.lfoRateHz = abd::abdrsys8::plugin::curves::lfoRateHz(rate01_);
    p.lfoFadeMs = abd::abdrsys8::plugin::curves::lfoFadeMs(fade01_);
    p.lfoKeyTrig = keyTrig_;
    p.lfoTrigEnv = trigEnv_;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float sync = readPort(inputs, 0, 0, i);
        if (sync > 0.5f && prevSync_ <= 0.5f) { voice_.lfoPhase = 0.0f; voice_.lfoFade = (p.lfoFadeMs <= 2.0f) ? 1.0f : 0.0f; }
        prevSync_ = sync;
        outputs[0].data[0][i] = PortBus::sanitizeSample(abd::abdrsys8::plugin::detail::stepLfo(voice_, p, sr_));
    }
}

void Sys8Osc1Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v) osc_[v].prepare(sampleRate);
    reset();
}

void Sys8Osc1Module::reset() noexcept
{
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v)
    {
        osc_[v].reset(static_cast<uint32_t>(0x13579BDFu + v * 977u));
        morphPhase_[v] = 0.0f;
    }
    lastChannels_ = 1;
}

void Sys8Osc1Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_osc1_color: color_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_osc1_cross_mod: crossMod_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_osc1_octave: octave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_osc1_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_osc1_variation: variation_ = std::clamp(static_cast<int>(std::lround(value)), 1, 4); break;
        case spec::ParamId::sys8_osc1_coarse: coarse_ = std::clamp(value, -11.0f, 11.0f); break;
        case spec::ParamId::sys8_osc1_fine: fine_ = std::clamp(value, -100.0f, 100.0f); break;
        default: break;
    }
}

void Sys8Osc1Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 2, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { osc_[v].reset(); morphPhase_[v] = 0.0f; }
    lastChannels_ = channels;

    const float octOffset = static_cast<float>(octave_ - 3) + coarse_ / 12.0f + fine_ / 1200.0f;
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vOct = readPort(inputs, 0, ch, i);
            const float modIn = readPort(inputs, 1, ch, i);
            const float freqHz = kC4Hz * std::pow(2.0f, std::clamp(vOct + octOffset, -5.0f, 6.0f));
            bool wrap = false;
            float frac = 0.0f, sub1 = 0.0f, sub2 = 0.0f;
            const float col = std::clamp(color_ + modIn * 0.45f, 0.0f, 1.0f);
            float out = osc_[ch].processSample(freqHz, wave_, false, col, crossMod_ * modIn * kTwoPi, wrap, frac, sub1, sub2);
            if (variation_ >= 2)
                out = abd::abdrsys8::plugin::detail::applyOscMorph(freqHz, col, wave_, variation_, morphPhase_[ch], sr_);
            out = PortBus::sanitizeSample(out);
            outputs[0].data[ch][i] = out;
            outputs[1].data[ch][i] = out;
        }
    }
}

void Sys8Osc2Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v) osc_[v].prepare(sampleRate);
    reset();
}

void Sys8Osc2Module::reset() noexcept
{
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v)
    {
        osc_[v].reset(static_cast<uint32_t>(0x2468ACE0u + v * 977u));
        morphPhase_[v] = 0.0f;
        prevSync_[v] = 0.0f;
    }
    lastChannels_ = 1;
}

void Sys8Osc2Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_osc2_color: color_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_osc2_fine: fine_ = std::clamp(value, -100.0f, 100.0f); break;
        case spec::ParamId::sys8_osc2_octave: octave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_osc2_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_osc2_variation: variation_ = std::clamp(static_cast<int>(std::lround(value)), 1, 4); break;
        case spec::ParamId::sys8_osc2_coarse: coarse_ = std::clamp(value, -11.0f, 11.0f); break;
        case spec::ParamId::sys8_osc2_ring: ring_ = (value >= 0.5f); break;
        case spec::ParamId::sys8_osc2_sync: sync_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys8Osc2Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { osc_[v].reset(); morphPhase_[v] = 0.0f; prevSync_[v] = 0.0f; }
    lastChannels_ = channels;

    const float octOffset = static_cast<float>(octave_ - 3) + coarse_ / 12.0f + fine_ / 1200.0f;
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vOct = readPort(inputs, 0, ch, i);
            const float syncSig = readPort(inputs, 1, ch, i);
            if (sync_ && syncSig > 0.0f && prevSync_[ch] <= 0.0f) osc_[ch].forceSyncReset(0.0f);
            prevSync_[ch] = syncSig;
            const float freqHz = kC4Hz * std::pow(2.0f, std::clamp(vOct + octOffset, -5.0f, 6.0f));
            bool wrap = false;
            float frac = 0.0f, sub1 = 0.0f, sub2 = 0.0f;
            float out = osc_[ch].processSample(freqHz, wave_, false, color_, 0.0f, wrap, frac, sub1, sub2);
            if (variation_ >= 2)
                out = abd::abdrsys8::plugin::detail::applyOscMorph(freqHz, color_, wave_, variation_, morphPhase_[ch], sr_);
            if (ring_) out *= syncSig * 2.45f;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(out);
        }
    }
}

void Sys8Osc3Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    for (auto& v : voices_) v.prepare(sampleRate);
    reset();
}

void Sys8Osc3Module::reset() noexcept
{
    for (auto& v : voices_) v.reset();
    lastChannels_ = 1;
}

void Sys8Osc3Module::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_osc3_color: color_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_osc3_tune: tune_ = std::clamp(value, -1200.0f, 1200.0f); break;
        case spec::ParamId::sys8_osc3_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        default: break;
    }
}

void Sys8Osc3Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) voices_[v].reset();
    lastChannels_ = channels;

    abd::abdrsys8::plugin::Sys8Patch p{};
    p.osc3Wave = wave_;
    p.osc3Color = color_;
    const float tuneOct = tune_ / 1200.0f;

    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float freqHz = kC4Hz * std::pow(2.0f, std::clamp(readPort(inputs, 0, ch, i) + tuneOct, -5.0f, 6.0f));
            outputs[0].data[ch][i] = PortBus::sanitizeSample(abd::abdrsys8::plugin::detail::stepOsc3(voices_[ch], freqHz, p, sr_));
        }
    }
}

void Sys8VcfModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    for (auto& v : voices_) v.prepare(sampleRate);
    reset();
}

void Sys8VcfModule::reset() noexcept
{
    for (auto& v : voices_) v.reset();
    lastChannels_ = 1;
}

void Sys8VcfModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_vcf_cutoff: cutoff01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_vcf_resonance: res01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_vcf_hpf: hpf01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_vcf_env_amt: envAmt_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys8_vcf_key_track: keyTrack_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys8_vcf_type: type_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_vcf_variation: variation_ = std::clamp(static_cast<int>(std::lround(value)), 1, 8); break;
        default: break;
    }
}

void Sys8VcfModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) voices_[v].reset();
    lastChannels_ = channels;

    abd::abdrsys8::plugin::Sys8Patch p{};
    p.filterType = type_;
    p.filterVar = variation_;
    p.res01 = abd::abdrsys8::plugin::curves::resonanceFromRaw(res01_);
    p.hpfHz = abd::abdrsys8::plugin::curves::hpfHzFromRaw(hpf01_);
    const float baseCutHz = abd::abdrsys8::plugin::curves::cutoffHzFromRaw(cutoff01_);

    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readPort(inputs, 0, ch, i);
            const float lfo = readPort(inputs, 1, ch, i);
            const float env = readPort(inputs, 2, ch, i);
            const float vOct = readPort(inputs, 3, ch, i);
            const float cutHz = std::clamp(baseCutHz * std::exp2(env * envAmt_ * 8.2f + lfo * 2.5f + vOct * keyTrack_), 18.0f, 0.44f * sr_);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(abd::abdrsys8::plugin::detail::processFilterVar(voices_[ch], x, cutHz, sr_, p));
        }
    }
}

} // namespace abd::axmod::dsp
