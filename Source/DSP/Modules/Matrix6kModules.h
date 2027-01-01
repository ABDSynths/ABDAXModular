#pragma once

#include "Core/IModuleDsp.h"
#include "Core/Polyphony.h"
#include <DspCore/DspCem3396Vcf.h>
#include <SynthEngines/Matrix6k/Matrix6kCurves.h>
#include <SynthEngines/Matrix6k/Matrix6kModulators.h>
#include <SynthEngines/Matrix6k/Matrix6kPatch.h>
#include <SynthEngines/Matrix6k/Matrix6kWaveConverter.h>

#include <array>
#include <cstdint>
#include <memory>

namespace abd::axmod::dsp {

class Matrix6kDcoModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_dco; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::matrix6k::dsp::Matrix6kWaveConverter, kMaxPolyVoices> conv_{};
    std::array<float, kMaxPolyVoices> prevSync_{};
    float freq_{0.0f}, shape_{0.0f}, pw_{31.0f}, detune_{0.0f};
    int waves_{2}, syncMode_{0};
    bool noise_{false};
    std::uint32_t lastChannels_{1};
};

class Matrix6kVcfModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_vcf; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::dsp::Cem3396Vcf, kMaxPolyVoices> filter_{};
    float cutoff_{127.0f}, resonance_{0.0f}, fmDepth_{0.0f}, cvAmt_{0.5f}, keyTrack_{0.0f};
    std::uint32_t lastChannels_{1};
};

class Matrix6kVcaModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_vca; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<float, kMaxPolyVoices> smoothLog_{}, smoothLin_{};
    float mix_{63.0f}, vca1Level_{63.0f}, cvAmt_{1.0f}, smoothK_{0.01f};
    std::uint32_t lastChannels_{1};
};

class Matrix6kEnvModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_env; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<abd::matrix6k::dsp::Matrix6kVoiceModState, kMaxPolyVoices> mod_{};
    std::array<bool, kMaxPolyVoices> prevGate_{};
    abd::matrix6k::dsp::Matrix6kPatch patch_{};
    abd::matrix6k::dsp::Matrix6kGlobalModState global_{};
    float sr_{48000.0f};
    std::uint32_t lastChannels_{1};
};

class Matrix6kLfoModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_lfo; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    abd::matrix6k::dsp::Matrix6kVoiceModState mod_{};
    abd::matrix6k::dsp::Matrix6kPatch patch_{};
    abd::matrix6k::dsp::Matrix6kGlobalModState global_{};
    float prevSync_{0.0f}, sr_{48000.0f};
};

class Matrix6kRampModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::matrix6k_ramp; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

private:
    std::array<float, kMaxPolyVoices> level_{};
    std::array<bool, kMaxPolyVoices> active_{}, prevGate_{};
    float rate_{20.0f}, sr_{48000.0f};
    int mode_{0};
    std::array<float, 5> pts_{0.0f, 16.0f, 32.0f, 48.0f, 63.0f};
    std::uint32_t lastChannels_{1};
};

std::shared_ptr<IModuleDsp> createMatrix6kModule(spec::ModuleId id);

} // namespace abd::axmod::dsp
