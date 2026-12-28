#include "Modules/Sys1mModules.h"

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

inline float nextWhiteNoise(std::uint32_t& rng) noexcept
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return static_cast<float>(static_cast<std::int32_t>(rng)) * (1.0f / 2147483648.0f);
}
} // namespace

void Sys1mMixerModule::prepare(double, std::uint32_t) noexcept { reset(); }

void Sys1mMixerModule::reset() noexcept
{
    for (std::size_t v = 0; v < kMaxPolyVoices; ++v)
    {
        rng_[v] = static_cast<std::uint32_t>(0x9E3779B9u + v * 313u);
        pinkB0_[v] = pinkB1_[v] = pinkB2_[v] = 0.0f;
    }
}

void Sys1mMixerModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_mixer_osc1: osc1_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_mixer_osc2: osc2_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_mixer_sub: sub_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_mixer_noise: noise_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_mixer_noise_type: whiteNoise_ = (value >= 0.5f); break;
        default: break;
    }
}

void Sys1mMixerModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);
    const float g1 = abd::sys1m::dsp::mixerLinearGain(osc1_);
    const float g2 = abd::sys1m::dsp::mixerLinearGain(osc2_);
    const float gSub = abd::sys1m::dsp::mixerLinearGain(sub_);
    const float gNoise = abd::sys1m::dsp::mixerLinearGain(noise_);

    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float w = nextWhiteNoise(rng_[ch]);
            float nz = w;
            if (!whiteNoise_)
            {
                pinkB0_[ch] = 0.99765f * pinkB0_[ch] + w * 0.0990460f;
                pinkB1_[ch] = 0.96300f * pinkB1_[ch] + w * 0.2965164f;
                pinkB2_[ch] = 0.57000f * pinkB2_[ch] + w * 1.0526913f;
                nz = (pinkB0_[ch] + pinkB1_[ch] + pinkB2_[ch] + w * 0.1848f) * 0.22f;
            }
            const float mix = g1 * readPort(inputs, 0, ch, i) + g2 * readPort(inputs, 1, ch, i)
                            + gSub * readPort(inputs, 2, ch, i) + gNoise * nz * 0.35f;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(mix);
        }
    }
}

void Sys1mPitchEnvModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    idxAtk_ = abd::sys1m::dsp::findParamIndexById("pitch_env_attack");
    idxDec_ = abd::sys1m::dsp::findParamIndexById("pitch_env_decay");
    reset();
}

void Sys1mPitchEnvModule::reset() noexcept
{
    for (auto& e : env_) e.reset();
    prevGate_.fill(0.0f);
    lastChannels_ = 1;
}

void Sys1mPitchEnvModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_pitch_env_depth: depth_ = std::clamp(value, -1.0f, 1.0f); break;
        case spec::ParamId::sys1m_pitch_env_attack: attack01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_pitch_env_decay: decay01_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void Sys1mPitchEnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { env_[v].reset(); prevGate_[v] = 0.0f; }
    lastChannels_ = channels;

    const float atkSec = (idxAtk_ >= 0) ? abd::sys1m::dsp::normalizedToDomainByIndex(static_cast<std::size_t>(idxAtk_), attack01_) : 0.01f;
    const float decSec = (idxDec_ >= 0) ? abd::sys1m::dsp::normalizedToDomainByIndex(static_cast<std::size_t>(idxDec_), decay01_) : 0.2f;
    const float ta = abd::sys1m::dsp::hwAmpAttackTa(atkSec);
    const float td = abd::sys1m::dsp::hwPitchDecayTd(decSec);

    const float dt = 1.0f / std::max(1000.0f, sampleRate_);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        auto& e = env_[ch];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = readPort(inputs, 0, ch, i);
            if (gate > 0.5f && prevGate_[ch] <= 0.5f) e.gateOn(true);
            else if (gate <= 0.5f && prevGate_[ch] > 0.5f) e.gateOff();
            prevGate_[ch] = gate;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(depth_ * 2.0f * e.tick(dt, ta, td, 0.0f, td, true));
        }
    }
}

void Sys1mEnvModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0);
    idxAtk_ = abd::sys1m::dsp::findParamIndexById("amp_attack");
    idxDec_ = abd::sys1m::dsp::findParamIndexById("amp_decay");
    idxRel_ = abd::sys1m::dsp::findParamIndexById("amp_release");
    reset();
}

void Sys1mEnvModule::reset() noexcept
{
    for (auto& e : env_) e.reset();
    prevGate_.fill(0.0f);
    lastChannels_ = 1;
}

void Sys1mEnvModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_env_attack: attack01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_env_decay: decay01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_env_sustain: sustain_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_env_release: release01_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_env_curve: curve_ = std::clamp(static_cast<int>(std::lround(value)), 0, 1); break;
        default: break;
    }
}

void Sys1mEnvModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);
    if (channels < lastChannels_)
        for (std::uint32_t v = channels; v < lastChannels_; ++v) { env_[v].reset(); prevGate_[v] = 0.0f; }
    lastChannels_ = channels;

    const float atkSec = (idxAtk_ >= 0) ? abd::sys1m::dsp::normalizedToDomainByIndex(static_cast<std::size_t>(idxAtk_), attack01_) : 0.01f;
    const float decSec = (idxDec_ >= 0) ? abd::sys1m::dsp::normalizedToDomainByIndex(static_cast<std::size_t>(idxDec_), decay01_) : 0.2f;
    const float relSec = (idxRel_ >= 0) ? abd::sys1m::dsp::normalizedToDomainByIndex(static_cast<std::size_t>(idxRel_), release01_) : 0.2f;
    const float ta = (curve_ == 1) ? abd::sys1m::dsp::hwFilterAttackTa(atkSec) : abd::sys1m::dsp::hwAmpAttackTa(atkSec);
    const float td = (curve_ == 1) ? abd::sys1m::dsp::hwFilterDecayTd(decSec) : abd::sys1m::dsp::hwAmpDecayTd(decSec);
    const float tr = (curve_ == 1) ? abd::sys1m::dsp::hwFilterReleaseTr(relSec) : abd::sys1m::dsp::hwAmpReleaseTr(relSec);

    const float dt = 1.0f / std::max(1000.0f, sampleRate_);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        auto& e = env_[ch];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = readPort(inputs, 0, ch, i);
            if (gate > 0.5f && prevGate_[ch] <= 0.5f) e.gateOn(true);
            else if (gate <= 0.5f && prevGate_[ch] > 0.5f) e.gateOff();
            prevGate_[ch] = gate;
            outputs[0].data[ch][i] = PortBus::sanitizeSample(e.tick(dt, ta, td, sustain_, tr, true));
        }
    }
}

void Sys1mVcaModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::sys1m_vca_level) level_ = std::clamp(value, 0.0f, 1.0f);
    else if (param == spec::ParamId::sys1m_vca_cv_amt) cvAmt_ = std::clamp(value, 0.0f, 1.0f);
}

void Sys1mVcaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);
    for (std::uint32_t ch = 0; ch < channels; ++ch)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float sig = readPort(inputs, 0, ch, i);
            const float env = readPort(inputs, 1, ch, i);
            const float gain = level_ * std::clamp(1.0f - cvAmt_ + cvAmt_ * env, 0.0f, 1.5f);
            outputs[0].data[ch][i] = PortBus::sanitizeSample(sig * gain);
        }
    }
}

void Sys1mScatterModule::prepare(double sampleRate, std::uint32_t) noexcept { scatter_.prepare(sampleRate); }
void Sys1mScatterModule::reset() noexcept { scatter_.reset(); }

void Sys1mScatterModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_scatter_type: type_ = std::clamp(static_cast<int>(std::lround(value)), 0, 10); break;
        case spec::ParamId::sys1m_scatter_depth: depth_ = std::clamp(static_cast<int>(std::lround(value)), 0, 10); break;
        case spec::ParamId::sys1m_scatter_bpm: bpm_ = std::clamp(value, 40.0f, 240.0f); break;
        default: break;
    }
}

void Sys1mScatterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    float bufL[kSubBlockSize]{}, bufR[kSubBlockSize]{};
    int depSum = 0;
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float l = readPort(inputs, 0, 0, i);
        const float r = inputs ? readPort(inputs, 1, 0, i) : l;
        bufL[i] = l;
        bufR[i] = (std::abs(r) > 1e-7f) ? r : l;
        depSum += static_cast<int>(std::lround(readPort(inputs, 2, 0, i) * 5.0f));
    }
    const int effDepth = std::clamp(depth_ + (n > 0 ? depSum / static_cast<int>(n) : 0), 0, 10);
    scatter_.processBlock(bufL, bufR, static_cast<int>(n), type_, effDepth, bpm_);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        outputs[0].data[0][i] = PortBus::sanitizeSample(bufL[i]);
        outputs[1].data[0][i] = PortBus::sanitizeSample(bufR[i]);
    }
}

std::shared_ptr<IModuleDsp> createSys1mModule(spec::ModuleId id)
{
    switch (id)
    {
        case spec::ModuleId::sys1m_osc: return std::make_shared<Sys1mOscModule>();
        case spec::ModuleId::sys1m_vcf: return std::make_shared<Sys1mVcfModule>();
        case spec::ModuleId::sys1m_lfo: return std::make_shared<Sys1mLfoModule>();
        case spec::ModuleId::sys1m_mixer: return std::make_shared<Sys1mMixerModule>();
        case spec::ModuleId::sys1m_pitch_env: return std::make_shared<Sys1mPitchEnvModule>();
        case spec::ModuleId::sys1m_env: return std::make_shared<Sys1mEnvModule>();
        case spec::ModuleId::sys1m_vca: return std::make_shared<Sys1mVcaModule>();
        case spec::ModuleId::sys1m_scatter: return std::make_shared<Sys1mScatterModule>();
        default: return nullptr;
    }
}

} // namespace abd::axmod::dsp
