#pragma once

#include "Core/IModuleDsp.h"
#include "Core/Polyphony.h"
#include <SynthEngines/Sys1m/Sys1mOscillator.h>
#include <SynthEngines/Sys8/Sys8Curves.h>
#include <SynthEngines/Sys8/Sys8EffectsBus.h>
#include <SynthEngines/Sys8/Sys8MorphTables.h>
#include <SynthEngines/Sys8/Sys8Patch.h>
#include <SynthEngines/Sys8/Sys8VoiceState.h>

#include <array>
#include <cstdint>
#include <memory>

namespace abd::axmod::dsp {

class Sys8LfoModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_lfo; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::abdrsys8::plugin::Sys8Voice voice_{};
    float rate01_{0.33f}, fade01_{0.0f}, prevSync_{0.0f}, sr_{48000.0f};
    int wave_{0}, variation_{1};
    bool keyTrig_{false}, trigEnv_{false};
};

class Sys8Osc1Module final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_osc1; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::sys1m::dsp::Sys1mOscillator, kMaxPolyVoices> osc_{};
    std::array<float, kMaxPolyVoices> morphPhase_{};
    float color_{0.25f}, crossMod_{0.0f}, coarse_{0.0f}, fine_{0.0f}, sr_{48000.0f};
    int wave_{0}, octave_{3}, variation_{1};
    std::uint32_t lastChannels_{1};
};

class Sys8Osc2Module final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_osc2; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::sys1m::dsp::Sys1mOscillator, kMaxPolyVoices> osc_{};
    std::array<float, kMaxPolyVoices> morphPhase_{};
    std::array<float, kMaxPolyVoices> prevSync_{};
    float color_{0.25f}, fine_{0.0f}, coarse_{0.0f}, sr_{48000.0f};
    int wave_{0}, octave_{3}, variation_{1};
    bool ring_{false}, sync_{false};
    std::uint32_t lastChannels_{1};
};

class Sys8Osc3Module final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_osc3; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::abdrsys8::plugin::Sys8Voice, kMaxPolyVoices> voices_{};
    float color_{0.0f}, tune_{0.0f}, sr_{48000.0f};
    int wave_{0};
    std::uint32_t lastChannels_{1};
};

class Sys8VcfModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_vcf; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::abdrsys8::plugin::Sys8Voice, kMaxPolyVoices> voices_{};
    float cutoff01_{0.71f}, res01_{0.16f}, hpf01_{0.0f}, envAmt_{0.19f}, keyTrack_{0.0f}, sr_{48000.0f};
    int type_{0}, variation_{1};
    std::uint32_t lastChannels_{1};
};

class Sys8MixerModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_mixer; }
    void prepare(double, std::uint32_t) noexcept override { reset(); }
    void reset() noexcept override { voice_.rng = 0x13579BDFu; voice_.pinkState = 0.0f; }
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::abdrsys8::plugin::Sys8Voice voice_{};
    float osc1_{0.78f}, osc2_{0.35f}, osc3_{0.0f}, noise_{0.0f};
    bool noiseWhite_{true};
};

class Sys8PitchEnvModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_pitch_env; }
    void prepare(double sampleRate, std::uint32_t) noexcept override { sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0); reset(); }
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<float, kMaxPolyVoices> env_{};
    std::array<int, kMaxPolyVoices> stage_{};
    std::array<float, kMaxPolyVoices> prevGate_{};
    float amount_{0.0f}, attack01_{0.0f}, decay01_{0.16f}, sr_{48000.0f};
    std::uint32_t lastChannels_{1};
};

class Sys8EnvModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_env; }
    void prepare(double sampleRate, std::uint32_t) noexcept override { sr_ = static_cast<float>(sampleRate > 1000.0 ? sampleRate : 48000.0); reset(); }
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<float, kMaxPolyVoices> env_{};
    std::array<int, kMaxPolyVoices> stage_{};
    std::array<float, kMaxPolyVoices> prevGate_{};
    float attack01_{0.02f}, decay01_{0.35f}, sustain01_{0.71f}, release01_{0.27f}, sr_{48000.0f};
    int curve_{0};
    std::uint32_t lastChannels_{1};
};

class Sys8VcaModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_vca; }
    void prepare(double, std::uint32_t) noexcept override {}
    void reset() noexcept override {}
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    float level_{0.82f}, tone_{0.0f}, velSens_{0.0f};
};

class Sys8FxModule final : public IModuleDsp
{
public:
    Sys8FxModule() : bus_(std::make_unique<abd::abdrsys8::plugin::Sys8EffectsBus>()) {}
    spec::ModuleId id() const noexcept override { return spec::ModuleId::sys8_fx; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::unique_ptr<abd::abdrsys8::plugin::Sys8EffectsBus> bus_;
    abd::abdrsys8::plugin::Sys8Patch patch_{};
    float dlyTime01_{0.38f};
};

std::shared_ptr<IModuleDsp> createSys8Module(spec::ModuleId id);

} // namespace abd::axmod::dsp
