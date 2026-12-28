#pragma once

#include "Core/IModuleDsp.h"
#include "Core/Polyphony.h"
#include <DspEffects/DspRolandSys1mFx.h>
#include <SynthEngines/Sys1m/Sys1mOscillator.h>
#include <SynthEngines/Sys1m/Sys1mFilter.h>
#include <SynthEngines/Sys1m/Sys1mModulators.h>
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
    int wave_{0};
    bool extended_{false};
    int rangeIdx_{3};
    float color_{0.0f};
    float colorMod_{0.5f};
    float coarseSemi_{0.0f};
    float fineCents_{0.0f};
    float xmod_{0.0f};
    bool ring_{false};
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
    float cutoff01_{0.75f};
    float resonance_{0.15f};
    float hpf01_{0.0f};
    bool lpf12dB_{false};
    float cvAmt_{0.5f};
    float lfoAmt_{0.25f};
    float keyTrack_{0.0f};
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
    int wave_{0};
    float rate01_{0.35f};
    float fade01_{0.0f};
    bool keyTrig_{false};
    bool bipolar_{true};
    float prevSync_{0.0f};
};

class Sys1mAmpModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys1m_amp; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::dsp::DspRolandSys1mToneCrusher toneCrusher_{};
    float level_{0.85f};
    float cvAmt_{1.0f};
    float tonePct_{0.0f};
    float crusherPct_{0.0f};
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
    int type_{1};
    int depth_{5};
    float bpm_{120.0f};
};

std::shared_ptr<IModuleDsp> createSys1mModule(spec::ModuleId id);

} // namespace abd::axmod::dsp
