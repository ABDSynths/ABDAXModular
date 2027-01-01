#include "Modules/Sys8Modules.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

namespace {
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

void Sys8MixerModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_mixer_osc1: osc1_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_mixer_osc2: osc2_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_mixer_osc3: osc3_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_mixer_noise: noise_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_mixer_noise_type: noiseWhite_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys8MixerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    const float g1 = abd::abdrsys8::plugin::curves::mixerGainLinear(osc1_, 0.0f);
    const float g2 = abd::abdrsys8::plugin::curves::mixerGainLinear(osc2_, 0.0f);
    const float g3 = abd::abdrsys8::plugin::curves::mixerGainLinear(osc3_, 1.34f);
    const float gn = abd::abdrsys8::plugin::curves::mixerGainLinear(noise_, -4.47f);
    abd::abdrsys8::plugin::Sys8Patch p{};
    p.noiseWhite = noiseWhite_;

    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float sum = readPort(inputs, 0, ch, i) * g1 + readPort(inputs, 1, ch, i) * g2
                            + readPort(inputs, 2, ch, i) * g3 + abd::abdrsys8::plugin::detail::stepNoise(voice_, p) * gn;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(abd::abdrsys8::plugin::curves::mixerBusSaturate(sum));
        }
    }
}

void Sys8PitchEnvModule::reset() noexcept
{
    env_.fill(0.0f);
    stage_.fill(0);
    prevGate_.fill(0.0f);
    lastChannels_ = 1;
}

void Sys8PitchEnvModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_pitch_env_amount: amount_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys8_pitch_env_attack: attack01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_pitch_env_decay: decay01_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void Sys8PitchEnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { env_[v] = 0.0f; stage_[v] = 0; prevGate_[v] = 0.0f; }
    lastChannels_ = channels;

    const float atkMs = abd::abdrsys8::plugin::curves::pitchEnvAttackMs(attack01_);
    const float decMs = abd::abdrsys8::plugin::curves::pitchEnvDecayT20Ms(decay01_);
    const float scaleOct = amount_ * (abd::abdrsys8::plugin::curves::kPitchEnvMaxSt / 12.0f);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = readPort(inputs, 0, ch, i);
            if (gate > 0.5f && prevGate_[ch] <= 0.5f) { stage_[ch] = 1; env_[ch] = 0.0f; }
            prevGate_[ch] = gate;
            const float e = abd::abdrsys8::plugin::detail::stepAd(env_[ch], stage_[ch], atkMs, decMs, sr_);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(e * scaleOct);
        }
    }
}

void Sys8EnvModule::reset() noexcept
{
    env_.fill(0.0f);
    stage_.fill(3);
    prevGate_.fill(0.0f);
    lastChannels_ = 1;
}

void Sys8EnvModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_env_attack: attack01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_env_decay: decay01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_env_sustain: sustain01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_env_release: release01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_env_curve: curve_ = std::clamp(static_cast<int>(std::lround(value)), 0, 1); break;
        default: break;
    }
}

void Sys8EnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { env_[v] = 0.0f; stage_[v] = 3; prevGate_[v] = 0.0f; }
    lastChannels_ = channels;

    const float atkMs = (curve_ == 1) ? abd::abdrsys8::plugin::curves::fltAttackMs(attack01_) : abd::abdrsys8::plugin::curves::ampAttackMs(attack01_);
    const float decMs = (curve_ == 1) ? abd::abdrsys8::plugin::curves::fltDecayT20Ms(decay01_) : abd::abdrsys8::plugin::curves::ampDecayT20Ms(decay01_);
    const float sus01 = (curve_ == 1) ? abd::abdrsys8::plugin::curves::fltSustainNorm(sustain01_) : abd::abdrsys8::plugin::curves::ampSustainLinear(sustain01_);
    const float relMs = (curve_ == 1) ? abd::abdrsys8::plugin::curves::fltReleaseT20Ms(release01_) : abd::abdrsys8::plugin::curves::ampReleaseT20Ms(release01_);

    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = readPort(inputs, 0, ch, i);
            if (gate > 0.5f && prevGate_[ch] <= 0.5f) stage_[ch] = 1;
            else if (gate <= 0.5f && prevGate_[ch] > 0.5f) stage_[ch] = 3;
            prevGate_[ch] = gate;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(abd::abdrsys8::plugin::detail::stepAdsr(env_[ch], stage_[ch], atkMs, decMs, sus01, relMs, sr_));
        }
    }
}

void Sys8VcaModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_vca_level: level_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_vca_tone: tone_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys8_vca_vel_sens: velSens_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void Sys8VcaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);
    float loG = 1.0f, hiG = 1.0f;
    abd::abdrsys8::plugin::curves::ampToneGains(tone_, loG, hiG);
    const float gain = level_ * (0.5f * (loG + hiG)) * (1.0f - 0.15f * velSens_);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readPort(inputs, 0, ch, i);
            const float env = std::max(0.0f, readPort(inputs, 1, ch, i));
            outputs[0].data[ch][i] = PortBus::sanitizeSample(x * env * gain);
        }
    }
}

void Sys8FxModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    bus_->prepare(sampleRate);
    patch_.delayTimeSec = abd::abdrsys8::plugin::curves::delayTimeSec(dlyTime01_);
}

void Sys8FxModule::reset() noexcept
{
    bus_->reset();
}

void Sys8FxModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys8_fx_fx_type: patch_.fxType = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_fx_fx_depth: patch_.fxDepth = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_fx_fx_tone: patch_.fxTone = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys8_fx_dly_type: patch_.delayType = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_fx_dly_level: patch_.delayLevel = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_fx_dly_time: dlyTime01_ = std::clamp(value, 0.0f, 1.0f); patch_.delayTimeSec = abd::abdrsys8::plugin::curves::delayTimeSec(dlyTime01_); break;
        case spec::ParamId::sys8_fx_rev_type: patch_.reverbType = std::clamp(static_cast<int>(std::lround(value)), 0, 5); break;
        case spec::ParamId::sys8_fx_rev_level: patch_.reverbLevel = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys8_fx_rev_time: patch_.reverbTime = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void Sys8FxModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    setOutputChannels(outputs, 2, 1);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        float l = readPort(inputs, 0, 0, i);
        float r = readPort(inputs, 1, 0, i);
        bus_->processSample(l, r, patch_);
        outputs[0].data[0][i] = PortBus::sanitizeSample(l);
        outputs[1].data[0][i] = PortBus::sanitizeSample(r);
    }
}

std::shared_ptr<IModuleDsp> createSys8Module(spec::ModuleId id)
{
    switch (id)
    {
        case spec::ModuleId::sys8_lfo:       return std::make_shared<Sys8LfoModule>();
        case spec::ModuleId::sys8_osc1:      return std::make_shared<Sys8Osc1Module>();
        case spec::ModuleId::sys8_osc2:      return std::make_shared<Sys8Osc2Module>();
        case spec::ModuleId::sys8_osc3:      return std::make_shared<Sys8Osc3Module>();
        case spec::ModuleId::sys8_mixer:     return std::make_shared<Sys8MixerModule>();
        case spec::ModuleId::sys8_pitch_env: return std::make_shared<Sys8PitchEnvModule>();
        case spec::ModuleId::sys8_vcf:       return std::make_shared<Sys8VcfModule>();
        case spec::ModuleId::sys8_env:       return std::make_shared<Sys8EnvModule>();
        case spec::ModuleId::sys8_vca:       return std::make_shared<Sys8VcaModule>();
        case spec::ModuleId::sys8_fx:        return std::make_shared<Sys8FxModule>();
        default:                             return nullptr;
    }
}

} // namespace abd::axmod::dsp
