#include "Modules/Sys1mModules.h"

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

inline float sys1mLpfHz(float norm01) noexcept
{
    return 20.0f * std::pow(1000.0f, std::clamp(norm01, 0.0f, 1.0f));
}

inline float sys1mHpfHz(float norm01) noexcept
{
    const float u = std::clamp(norm01, 0.0f, 1.0f);
    return (u <= 0.005f) ? 10.0f : 10.0f * std::pow(1200.0f, u);
}

inline float sys1mLfoHz(float norm01) noexcept
{
    return 0.05f * std::pow(3920.0f, std::clamp(norm01, 0.0f, 1.0f));
}
} // namespace

void Sys1mOscModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v)
        osc_[v].prepare(sampleRate);
    reset();
}

void Sys1mOscModule::reset() noexcept
{
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v)
    {
        osc_[v].reset(static_cast<uint32_t>(0x13579BDFu + v * 977u));
        prevSync_[v] = 0.0f;
    }
    lastChannels_ = 1;
}

void Sys1mOscModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_osc_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys1m_osc_variant: extended_ = (value >= 0.5f); break;
        case spec::ParamId::sys1m_osc_range: rangeIdx_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys1m_osc_color: color_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_osc_color_mod: colorMod_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys1m_osc_coarse: coarseSemi_ = std::clamp(value, -11.0f, 11.0f); break;
        case spec::ParamId::sys1m_osc_fine: fineCents_ = std::clamp(value, -100.0f, 100.0f); break;
        case spec::ParamId::sys1m_osc_xmod: xmod_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_osc_ring: ring_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys1mOscModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 5);
    setOutputChannels(outputs, 3, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { osc_[v].reset(); prevSync_[v] = 0.0f; }
    lastChannels_ = channels;

    const float rangeOct = static_cast<float>(rangeIdx_ - 3);
    const float coarseOct = coarseSemi_ / 12.0f;
    const float fineOct = fineCents_ / 1200.0f;
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        auto& o = osc_[ch];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vOct = readPort(inputs, 0, ch, i);
            const float colCv = readPort(inputs, 1, ch, i);
            const float xmodSig = readPort(inputs, 2, ch, i);
            const float syncSig = readPort(inputs, 3, ch, i);
            if (syncSig > 0.0f && prevSync_[ch] <= 0.0f) o.forceSyncReset(0.0f);
            prevSync_[ch] = syncSig;

            const float freqHz = kC4Hz * std::pow(2.0f, std::clamp(vOct + rangeOct + coarseOct + fineOct, -5.0f, 6.0f));
            bool wrap = false;
            float frac = 0.0f, sub1 = 0.0f, sub2 = 0.0f;
            float out = o.processSample(freqHz, wave_, extended_, std::clamp(color_ + colCv * colorMod_, 0.0f, 1.0f),
                                        xmod_ * xmodSig * kTwoPi, wrap, frac, sub1, sub2);
            if (ring_) out *= readPort(inputs, 4, ch, i);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(out);
            outputs[1].data[ch][i] = PortBus::sanitizeSample(sub1);
            outputs[2].data[ch][i] = PortBus::sanitizeSample(sub2);
        }
    }
}

void Sys1mVcfModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (auto& f : filter_) f.prepare(sampleRate);
    reset();
}

void Sys1mVcfModule::reset() noexcept
{
    for (auto& f : filter_) f.reset();
    lastChannels_ = 1;
}

void Sys1mVcfModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_vcf_cutoff: cutoff01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_vcf_resonance: resonance_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_vcf_hpf: hpf01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_vcf_slope: lpf12dB_ = (value >= 0.5f); break;
        case spec::ParamId::sys1m_vcf_cv_amt: cvAmt_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys1m_vcf_lfo_amt: lfoAmt_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys1m_vcf_key_track: keyTrack_ = std::clamp(value, -1.0f, 1.0f); break;
        default: break;
    }
}

void Sys1mVcfModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 5);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) filter_[v].reset();
    lastChannels_ = channels;

    const float hpfHz = sys1mHpfHz(hpf01_);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        auto& f = filter_[ch];
        f.setTopology(hpfHz, lpf12dB_);
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float inSig = readPort(inputs, 0, ch, i);
            const float extSig = readPort(inputs, 1, ch, i);
            const float cutCv = readPort(inputs, 2, ch, i);
            const float lfoCv = readPort(inputs, 3, ch, i);
            const float vOct = readPort(inputs, 4, ch, i);
            const float norm = std::clamp(cutoff01_ + cvAmt_ * cutCv + lfoAmt_ * lfoCv + keyTrack_ * (vOct * 0.1f), 0.0f, 1.0f);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(f.processSample(inSig + extSig, sys1mLpfHz(norm), resonance_));
        }
    }
}

void Sys1mLfoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    lfo_.prepare(sampleRate);
    reset();
}

void Sys1mLfoModule::reset() noexcept
{
    lfo_.reset();
    prevSync_ = 0.0f;
}

void Sys1mLfoModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_lfo_wave: wave_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys1m_lfo_rate: rate01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_lfo_fade: fade01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_lfo_key_trig: keyTrig_ = (value >= 0.5f); break;
        case spec::ParamId::sys1m_lfo_bipolar: bipolar_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys1mLfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    const float fadeSec = fade01_ * 5.0f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float rateCv = readPort(inputs, 0, 0, i);
        const float syncSig = readPort(inputs, 1, 0, i);
        if (syncSig > 0.5f && prevSync_ <= 0.5f) lfo_.trigger(keyTrig_);
        prevSync_ = syncSig;
        const float rateHz = sys1mLfoHz(std::clamp(rate01_ + 0.5f * rateCv, 0.0f, 1.0f));
        const float val = lfo_.nextSample(wave_, rateHz, fadeSec);
        outputs[0].data[0][i] = PortBus::sanitizeSample(bipolar_ ? val : (val * 0.5f + 0.5f));
    }
}

} // namespace abd::axmod::dsp
