#pragma once

#include "Core/IModuleDsp.h"
#include "Core/Polyphony.h"
#include <DspPrimitives/abd_noise_gen.hpp>
#include <SynthCore/DualCurveAdsr.h>
#include <SynthEngines/Sys1m/Sys1mCddBridge.h>
#include <SynthEngines/Sys1m/Sys1mFilter.h>
#include <SynthEngines/Sys1m/Sys1mModulators.h>
#include <SynthEngines/Sys1m/Sys1mOscillator.h>
#include <SynthEngines/Sys1m/Sys1mScatter.h>

#include <array>
#include <cstdint>
#include <memory>

namespace abd::axmod::dsp {

class Sys1mOscModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_osc; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::sys1m::dsp::Sys1mOscillator, kMaxPolyVoices> osc_{};
    std::array<float, kMaxPolyVoices> prevSync_{};
    int wave_{0}, rangeIdx_{3};
    bool extended_{false}, ring_{false};
    float color_{0.0f}, colorMod_{0.5f}, coarseSemi_{0.0f}, fineCents_{0.0f}, xmod_{0.0f};
    std::uint32_t lastChannels_{1};
};

class Sys1mVcfModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_vcf; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::sys1m::dsp::Sys1mFilter, kMaxPolyVoices> filter_{};
    float cutoff01_{0.75f}, resonance_{0.15f}, hpf01_{0.0f};
    bool lpf12dB_{false};
    float cvAmt_{0.5f}, lfoAmt_{0.25f}, keyTrack_{0.0f};
    int idxLpf_{-1}, idxHpf_{-1};
    std::uint32_t lastChannels_{1};
};

class Sys1mLfoModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_lfo; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::sys1m::dsp::Sys1mLfo lfo_{};
    int wave_{0}, idxRate_{-1}, idxFade_{-1};
    float rate01_{0.35f}, fade01_{0.0f}, prevSync_{0.0f};
    bool keyTrig_{false}, bipolar_{true};
};

class Sys1mNoiseModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_noise; }
    void prepare(double, std::uint32_t) noexcept override { reset(); }
    void reset() noexcept override { noise_.reset(0x9E3779B9u); }
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::dsp::NoiseGenerator noise_{};
    bool whiteNoise_{false};
};

class Sys1mMixerModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_mixer; }
    void prepare(double, std::uint32_t) noexcept override {}
    void reset() noexcept override {}
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    float osc1_{0.8f}, osc2_{0.5f}, sub_{0.0f}, noise_{0.0f};
};

class Sys1mPitchEnvModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_pitch_env; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::synth::DualCurveAdsr, kMaxPolyVoices> env_{};
    std::array<float, kMaxPolyVoices> prevGate_{};
    float depth_{0.0f}, attack01_{0.0f}, decay01_{0.25f}, sampleRate_{48000.0f};
    int idxAtk_{-1}, idxDec_{-1};
    std::uint32_t lastChannels_{1};
};

class Sys1mEnvModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_env; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::synth::DualCurveAdsr, kMaxPolyVoices> env_{};
    std::array<float, kMaxPolyVoices> prevGate_{};
    float attack01_{0.01f}, decay01_{0.35f}, sustain_{0.7f}, release01_{0.3f}, sampleRate_{48000.0f};
    int curve_{0}, idxAtk_{-1}, idxDec_{-1}, idxRel_{-1};
    std::uint32_t lastChannels_{1};
};

class Sys1mVcaModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_vca; }
    void prepare(double, std::uint32_t) noexcept override {}
    void reset() noexcept override {}
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    float level_{0.85f}, cvAmt_{1.0f};
};

class Sys1mScatterModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_scatter; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::sys1m::dsp::Sys1mScatter scatter_{};
    int type_{1}, depth_{5};
    float bpm_{120.0f};
};

std::shared_ptr<IModuleDsp> createSys1mModule(spec::ModuleId id);

} // namespace abd::axmod::dsp
