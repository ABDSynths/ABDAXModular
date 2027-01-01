#include "Modules/Matrix6kModules.h"
#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {
namespace {
inline float readPort(const PortBus* inputs, int idx, std::uint32_t ch, std::uint32_t i) noexcept
{
    if (!inputs) return 0.0f;
    const auto& bus = inputs[idx];
    const std::uint32_t srcCh = (bus.activeChannels > 1 && ch < bus.activeChannels) ? ch : 0u;
    return PortBus::sanitizeSample(bus.data[srcCh][i]);
}
} // namespace

void Matrix6kDcoModule::prepare(double sr, std::uint32_t) noexcept { for (auto& c : conv_) c.prepare(sr); reset(); }
void Matrix6kDcoModule::reset() noexcept { for (auto& c : conv_) c.reset(); prevSync_.fill(0.0f); lastChannels_ = 1; }

void Matrix6kDcoModule::setParam(spec::ParamId p, float v) noexcept
{
    switch (p)
    {
        case spec::ParamId::matrix6k_dco_freq: freq_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_dco_shape: shape_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_dco_pw: pw_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_dco_waves: waves_ = std::clamp(static_cast<int>(std::lround(v)), 0, 3); break;
        case spec::ParamId::matrix6k_dco_sync_mode: syncMode_ = std::clamp(static_cast<int>(std::lround(v)), 0, 3); break;
        case spec::ParamId::matrix6k_dco_detune: detune_ = std::clamp(v, -31.0f, 31.0f); break;
        case spec::ParamId::matrix6k_dco_noise: noise_ = (v >= 0.5f); break;
        default: break;
    }
}

void Matrix6kDcoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t chs = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, chs);
    if (chs < lastChannels_) for (std::uint32_t v = chs; v < lastChannels_; ++v) conv_[v].reset();
    lastChannels_ = chs;

    const float detuneSemi = abd::matrix6k::dsp::dcoDetuneSemitones(static_cast<int>(std::lround(detune_)));
    for (std::uint32_t ch = 0; ch < chs; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitch = std::clamp(45.0f + readPort(inputs, 0, ch, i) * 12.0f + freq_ - 12.0f + detuneSemi, -12.0f, 127.0f);
            const float syncSig = readPort(inputs, 2, ch, i);
            const bool syncTrig = (syncMode_ > 0 && prevSync_[ch] <= 0.0f && syncSig > 0.0f);
            prevSync_[ch] = syncSig;

            abd::matrix6k::dsp::Matrix6kWaveConverter::Inputs in{};
            in.periodA = abd::matrix6k::dsp::midiNoteToDcoPeriodSec(pitch);
            in.periodB = syncTrig ? (in.periodA * 0.5f) : in.periodA;
            in.rtctA = (pitch >= abd::matrix6k::dsp::kHighRangePitchIndex)
                ? abd::matrix6k::dsp::kRtCtHighSec : abd::matrix6k::dsp::kRtCtLowSec;
            in.rtctB = in.rtctA;
            in.shapeNormA = shape_ / 63.0f;
            in.pwNormA = std::clamp((pw_ * 2.0f + 2.0f) / 128.0f + readPort(inputs, 1, ch, i) * 0.45f, 0.02f, 0.98f);
            in.pulseA = (waves_ & 1) != 0;
            in.slopedA = (waves_ & 2) != 0;
            in.slopedB = noise_;
            in.noiseB = noise_;
            in.syncMode = syncMode_;

            float outA = 0.0f, outB = 0.0f, nOut = 0.0f;
            conv_[ch].processSample(in, outA, outB, nOut);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(noise_ ? outB : outA);
        }
    }
}

void Matrix6kVcfModule::prepare(double sr, std::uint32_t) noexcept { for (auto& f : filter_) f.prepare(sr); reset(); }
void Matrix6kVcfModule::reset() noexcept { for (auto& f : filter_) f.reset(); lastChannels_ = 1; }

void Matrix6kVcfModule::setParam(spec::ParamId p, float v) noexcept
{
    switch (p)
    {
        case spec::ParamId::matrix6k_vcf_cutoff: cutoff_ = std::clamp(v, 0.0f, 127.0f); break;
        case spec::ParamId::matrix6k_vcf_resonance: resonance_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_vcf_fm_depth: fmDepth_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_vcf_cv_amt: cvAmt_ = std::clamp(v, -1.0f, 1.0f); break;
        case spec::ParamId::matrix6k_vcf_key_track: keyTrack_ = std::clamp(v, 0.0f, 1.0f); break;
        default: break;
    }
}

void Matrix6kVcfModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t chs = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, chs);
    if (chs < lastChannels_) for (std::uint32_t v = chs; v < lastChannels_; ++v) filter_[v].reset();
    lastChannels_ = chs;

    const float resK = abd::matrix6k::dsp::vcfResonanceToK(resonance_ / 63.0f);
    const float fmD = std::clamp((fmDepth_ / 63.0f) * (5.0f / 4.5f), 0.0f, 1.1f) * 2.0f;
    for (std::uint32_t ch = 0; ch < chs; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float inSig = readPort(inputs, 0, ch, i);
            const float fmSig = readPort(inputs, 1, ch, i);
            const float cv = readPort(inputs, 2, ch, i) * cvAmt_ * 64.0f;
            const float vOct = readPort(inputs, 3, ch, i) * keyTrack_ * 12.0f;
            const float hz = abd::matrix6k::dsp::vcfPitchToCutoffHz(cutoff_ - 12.0f + cv + vOct);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(filter_[ch].processSampleFm(inSig * 0.5f, hz, resK, fmSig, fmD));
        }
    }
}

void Matrix6kVcaModule::prepare(double sr, std::uint32_t) noexcept
{
    smoothK_ = 1.0f - std::exp(-1.0f / (0.0056f * static_cast<float>(sr > 1000.0 ? sr : 48000.0)));
    reset();
}
void Matrix6kVcaModule::reset() noexcept { smoothLog_.fill(0.0f); smoothLin_.fill(0.0f); lastChannels_ = 1; }

void Matrix6kVcaModule::setParam(spec::ParamId p, float v) noexcept
{
    switch (p)
    {
        case spec::ParamId::matrix6k_vca_mix: mix_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_vca_vca1_level: vca1Level_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_vca_cv_amt: cvAmt_ = std::clamp(v, 0.0f, 1.0f); break;
        default: break;
    }
}

void Matrix6kVcaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t chs = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, chs);
    lastChannels_ = chs;
    const float balA = abd::matrix6k::dsp::cemDifferentialBalanceA(mix_ / 63.0f);
    const float targetLog = vca1Level_ / 63.0f;
    for (std::uint32_t ch = 0; ch < chs; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float mix = readPort(inputs, 0, ch, i) * balA + readPort(inputs, 1, ch, i) * (1.0f - balA);
            const float cv = std::clamp(readPort(inputs, 2, ch, i) * cvAmt_, 0.0f, 1.0f);
            smoothLog_[ch] += (targetLog - smoothLog_[ch]) * smoothK_;
            smoothLin_[ch] += (cv - smoothLin_[ch]) * smoothK_;
            const float g = abd::matrix6k::dsp::cemLogVcaGain(smoothLog_[ch]) * abd::matrix6k::dsp::cemLinVcaGain(smoothLin_[ch]);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(mix * g * 0.5f);
        }
    }
}

void Matrix6kEnvModule::prepare(double sr, std::uint32_t) noexcept { sr_ = static_cast<float>(sr > 1000.0 ? sr : 48000.0); reset(); }
void Matrix6kEnvModule::reset() noexcept { for (auto& m : mod_) m.reset(); prevGate_.fill(false); lastChannels_ = 1; }

void Matrix6kEnvModule::setParam(spec::ParamId p, float v) noexcept
{
    auto& e = patch_.env[0];
    switch (p)
    {
        case spec::ParamId::matrix6k_env_attack: e.attack = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_decay: e.decay = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_sustain: e.sustain = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_release: e.release = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_amp: e.amplitude = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_delay: e.delay = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_env_mode: e.mode = std::clamp(static_cast<int>(std::lround(v)), 0, 2); break;
        default: break;
    }
}

void Matrix6kEnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t chs = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, chs);
    lastChannels_ = chs;
    const float dt = 1.0f / sr_;
    for (std::uint32_t ch = 0; ch < chs; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool g = (readPort(inputs, 0, ch, i) >= 0.5f);
            if (g && !prevGate_[ch]) mod_[ch].triggerNote(patch_, 60.0f, 1.0f, false);
            else if (!g && prevGate_[ch]) mod_[ch].releaseNote(0.5f);
            prevGate_[ch] = g;
            mod_[ch].stepControl(dt, patch_, global_);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(mod_[ch].env[0].out);
        }
    }
}

void Matrix6kLfoModule::prepare(double sr, std::uint32_t) noexcept { sr_ = static_cast<float>(sr > 1000.0 ? sr : 48000.0); reset(); }
void Matrix6kLfoModule::reset() noexcept { mod_.reset(); prevSync_ = 0.0f; }

void Matrix6kLfoModule::setParam(spec::ParamId p, float v) noexcept
{
    auto& l = patch_.lfo[0];
    switch (p)
    {
        case spec::ParamId::matrix6k_lfo_speed: l.speed = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_lfo_amp: l.amplitude = std::clamp(static_cast<int>(std::lround(v)), 0, 63); break;
        case spec::ParamId::matrix6k_lfo_wave: l.wave = std::clamp(static_cast<int>(std::lround(v)), 0, 6); break;
        case spec::ParamId::matrix6k_lfo_lag: l.lag = (v >= 0.5f) ? 1 : 0; break;
        case spec::ParamId::matrix6k_lfo_trigger: l.trigger = std::clamp(static_cast<int>(std::lround(v)), 0, 3); break;
        default: break;
    }
}

void Matrix6kLfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    setOutputChannels(outputs, 1, 1);
    const float dt = 1.0f / sr_;
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float sync = readPort(inputs, 0, 0, i);
        if (prevSync_ < 0.5f && sync >= 0.5f) mod_.lfo[0].phase = 0.0f;
        prevSync_ = sync;
        global_.pedal1 = readPort(inputs, 1, 0, i);
        patch_.lfo[0].sampleSource = 16;
        mod_.stepControl(dt, patch_, global_);
        outputs[0].data[0][i] = PortBus::sanitizeSample(mod_.lfo[0].out);
    }
}

void Matrix6kRampModule::prepare(double sr, std::uint32_t) noexcept { sr_ = static_cast<float>(sr > 1000.0 ? sr : 48000.0); reset(); }
void Matrix6kRampModule::reset() noexcept { level_.fill(0.0f); active_.fill(false); prevGate_.fill(false); lastChannels_ = 1; }

void Matrix6kRampModule::setParam(spec::ParamId p, float v) noexcept
{
    switch (p)
    {
        case spec::ParamId::matrix6k_ramp_ramp_rate: rate_ = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_ramp_ramp_mode: mode_ = std::clamp(static_cast<int>(std::lround(v)), 0, 3); break;
        case spec::ParamId::matrix6k_ramp_pt1: pts_[0] = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_ramp_pt2: pts_[1] = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_ramp_pt3: pts_[2] = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_ramp_pt4: pts_[3] = std::clamp(v, 0.0f, 63.0f); break;
        case spec::ParamId::matrix6k_ramp_pt5: pts_[4] = std::clamp(v, 0.0f, 63.0f); break;
        default: break;
    }
}

void Matrix6kRampModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t chs = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 2, chs);
    lastChannels_ = chs;
    const float inc = abd::matrix6k::dsp::rampRateToPerSec(rate_) / sr_;
    for (std::uint32_t ch = 0; ch < chs; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool g = (readPort(inputs, 0, ch, i) >= 0.5f);
            if (g && !prevGate_[ch]) { level_[ch] = 0.0f; active_[ch] = true; }
            prevGate_[ch] = g;
            if (active_[ch]) { level_[ch] = std::min(1.0f, level_[ch] + inc); if (level_[ch] >= 1.0f) active_[ch] = false; }
            outputs[0].data[ch][i] = PortBus::sanitizeSample(level_[ch]);
            const float x = std::clamp(readPort(inputs, 1, ch, i), 0.0f, 1.0f) * 4.0f;
            const int idx = std::clamp(static_cast<int>(x), 0, 3);
            const float a = pts_[static_cast<std::size_t>(idx)] / 63.0f;
            const float b = pts_[static_cast<std::size_t>(idx + 1)] / 63.0f;
            outputs[1].data[ch][i] = PortBus::sanitizeSample(a + (b - a) * (x - static_cast<float>(idx)));
        }
    }
}

std::shared_ptr<IModuleDsp> createMatrix6kModule(spec::ModuleId id)
{
    switch (id)
    {
        case spec::ModuleId::matrix6k_dco: return std::make_shared<Matrix6kDcoModule>();
        case spec::ModuleId::matrix6k_vcf: return std::make_shared<Matrix6kVcfModule>();
        case spec::ModuleId::matrix6k_vca: return std::make_shared<Matrix6kVcaModule>();
        case spec::ModuleId::matrix6k_env: return std::make_shared<Matrix6kEnvModule>();
        case spec::ModuleId::matrix6k_lfo: return std::make_shared<Matrix6kLfoModule>();
        case spec::ModuleId::matrix6k_ramp: return std::make_shared<Matrix6kRampModule>();
        default: return nullptr;
    }
}

} // namespace abd::axmod::dsp
