#pragma once

#include "Core/IModuleDsp.h"
#include "DspEffects/PolymorphicFxChassis.h"

#include <array>
#include <cstdint>

namespace abd::axmod::dsp {

// Modulo de interconexion con el rack FX externo (fx_rack_io).
// Loop (mode 0): estéreo por processStereo del chasis.
// Multibus (mode 1): 4 envíos mono y 4 retornos estéreo por processMultiBus.
class FxRackIoModule final : public IModuleDsp
{
public:
    spec::ModuleId id() const noexcept override { return spec::ModuleId::fx_rack_io; }
    void prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept override;
    void reset() noexcept override;
    void setParam(spec::ParamId param, float value) noexcept override;
    void process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept override;

    [[nodiscard]] abd::dsp::PolymorphicFxChassis& chassis() noexcept { return chassis_; }
    [[nodiscard]] const abd::dsp::PolymorphicFxChassis& chassis() const noexcept { return chassis_; }

private:
    abd::dsp::PolymorphicFxChassis chassis_{};
    int mode_{0}; // 0 Loop, 1 Multibus
    float dry_{1.0f};
    std::array<float, 4> send_{1.0f, 1.0f, 1.0f, 1.0f};
    std::array<float, 4> ret_{1.0f, 1.0f, 1.0f, 1.0f};
    bool bypass_{false};
};

} // namespace abd::axmod::dsp
