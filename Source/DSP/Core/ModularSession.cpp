#include "Core/ModularSession.h"
#include "Modules/FxRackIoModule.h"
#include "Modules/Wave2Modules.h"
#include "Modules/Wave31AnalysisModules.h"

#include <algorithm>

namespace abd::axmod::dsp {

void ModularSession::countModulePorts(spec::ModuleId id, std::uint16_t& numIn, std::uint16_t& numOut) noexcept
{
    const auto& ms = spec::moduleSpec(id);
    numIn = 0;
    numOut = 0;
    for (std::uint16_t i = 0; i < ms.portCount; ++i)
    {
        if (spec::kPorts[ms.firstPort + i].direction == spec::PortDirection::in) ++numIn;
        else ++numOut;
    }
}

void ModularSession::applySpecDefaults(IModuleDsp& mod, spec::ModuleId id) noexcept
{
    const auto& ms = spec::moduleSpec(id);
    for (std::uint16_t i = 0; i < ms.paramCount; ++i)
    {
        const auto& ps = spec::kParams[ms.firstParam + i];
        mod.setParam(ps.id, ps.defaultValue);
    }
}

void ModularSession::prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    diagPhase_ = 0.0;
    engine_.prepare(sampleRate_, maxBlockSize);
}

void ModularSession::reset() noexcept
{
    diagPhase_ = 0.0;
    lastPeakRms_.store(0.0f, std::memory_order_relaxed);
    engine_.reset();
}

void ModularSession::loadDefaultClassicMonoBass()
{
    const std::vector<std::pair<std::uint32_t, spec::ModuleId>> modules{
        {1, spec::ModuleId::midi_cv},
        {2, spec::ModuleId::vco},
        {3, spec::ModuleId::mixer},
        {4, spec::ModuleId::vcf},
        {5, spec::ModuleId::adsr},
        {6, spec::ModuleId::vca},
        {7, spec::ModuleId::vu_scope},
        {8, spec::ModuleId::audio_out},
    };

    const std::vector<GraphWireSpec> wires{
        {1, 0, 2, 0, false},
        {1, 1, 5, 0, false},
        {2, 0, 3, 0, true},
        {3, 0, 4, 0, false},
        {5, 0, 4, 1, false},
        {5, 0, 6, 1, false},
        {4, 0, 6, 0, false},
        {6, 0, 7, 0, true},
        {7, 0, 8, 0, false},
        {7, 0, 8, 1, false},
    };

    const std::vector<SessionParamInit> params{
        {2, spec::ParamId::vco_coarse, -12.0f},
        {4, spec::ParamId::vcf_cutoff, 620.0f},
        {4, spec::ParamId::vcf_resonance, 0.35f},
        {4, spec::ParamId::vcf_drive, 0.2f},
        {4, spec::ParamId::vcf_cv_amount, 0.65f},
    };

    liveInstances_.clear();
    retiredModules_.clear();
    applyGraph(modules, wires, params, 0, 8);
}

bool ModularSession::applyGraph(const std::vector<std::pair<std::uint32_t, spec::ModuleId>>& moduleSpecs,
                                const std::vector<GraphWireSpec>& wires,
                                const std::vector<SessionParamInit>& initialParams,
                                std::uint32_t audioInKey,
                                std::uint32_t audioOutKey,
                                const std::vector<MidiRouteSpec>& midiRoutes,
                                const std::vector<AudioBusPairSpec>& audioBuses,
                                const std::vector<MidiRouteSpec>& midiOutRoutes,
                                const std::vector<std::uint32_t>& bypassedKeys)
{
    std::unordered_map<std::uint32_t, std::shared_ptr<IModuleDsp>> nextMap;
    std::vector<GraphNodeSpec> nodes;
    nodes.reserve(moduleSpecs.size());

    VuScopeModule* nextScope = nullptr;
    TunerModule* nextTuner = nullptr;
    CvMeterModule* nextCvMeter = nullptr;
    DualScopeModule* nextDualScope = nullptr;
    FftAnalyzerModule* nextFft = nullptr;

    for (const auto& [key, mid] : moduleSpecs)
    {
        if (key == 0 || static_cast<std::size_t>(mid) >= spec::kModules.size()) continue;

        std::shared_ptr<IModuleDsp> mod;
        if (const auto it = liveInstances_.find(key); it != liveInstances_.end() && it->second && it->second->id() == mid)
        {
            mod = it->second;
        }
        else
        {
            mod = createWave1Module(mid);
            if (!mod) continue;
            applySpecDefaults(*mod, mid);
            mod->prepare(sampleRate_, static_cast<std::uint32_t>(kSubBlockSize));
            if (mid == spec::ModuleId::user_sampler)
            {
                if (const auto sit = liveSamples_.find(key); sit != liveSamples_.end() && sit->second)
                {
                    if (auto* sampler = dynamic_cast<UserSamplerModule*>(mod.get()))
                        sampler->setSamplePointer(sit->second.get());
                }
            }
            else if (mid == spec::ModuleId::quantizer)
            {
                if (const auto tit = liveTunings_.find(key); tit != liveTunings_.end())
                {
                    if (auto* quant = dynamic_cast<QuantizerModule*>(mod.get()))
                        quant->setTuningTable(tit->second.data());
                }
            }
            // Al reconstruir el grafo el texto se reaplica a la instancia nueva.
            applyTextParamsTo(mid, key, *mod);
        }

        nextMap[key] = mod;
        if (nextScope == nullptr && mid == spec::ModuleId::vu_scope)
            nextScope = dynamic_cast<VuScopeModule*>(mod.get());
        if (nextTuner == nullptr && mid == spec::ModuleId::tuner)
            nextTuner = dynamic_cast<TunerModule*>(mod.get());
        if (nextCvMeter == nullptr && mid == spec::ModuleId::cv_meter)
            nextCvMeter = dynamic_cast<CvMeterModule*>(mod.get());
        if (nextDualScope == nullptr && mid == spec::ModuleId::dual_scope)
            nextDualScope = dynamic_cast<DualScopeModule*>(mod.get());
        if (nextFft == nullptr && mid == spec::ModuleId::fft_analyzer)
            nextFft = dynamic_cast<FftAnalyzerModule*>(mod.get());

        std::uint16_t numIn = 0;
        std::uint16_t numOut = 0;
        countModulePorts(mid, numIn, numOut);
        const bool isBypassed = std::find(bypassedKeys.begin(), bypassedKeys.end(), key) != bypassedKeys.end();
        nodes.push_back(GraphNodeSpec{key, mid, numIn, numOut, mod, isBypassed});
    }

    auto compiled = CompiledGraph::build(nodes, wires, audioInKey, audioOutKey, midiRoutes, audioBuses, midiOutRoutes);
    if (!compiled) return false;

    for (const auto& [oldKey, oldMod] : liveInstances_)
    {
        if (nextMap.find(oldKey) == nextMap.end() && oldMod)
        {
            retiredModules_.push_back(oldMod);
        }
    }

    primaryScope_.store(nextScope, std::memory_order_release);
    primaryTuner_.store(nextTuner, std::memory_order_release);
    primaryCvMeter_.store(nextCvMeter, std::memory_order_release);
    primaryDualScope_.store(nextDualScope, std::memory_order_release);
    primaryFft_.store(nextFft, std::memory_order_release);
    audioOutKey_.store(audioOutKey, std::memory_order_relaxed);
    liveInstances_ = std::move(nextMap);

    if (fxRackOwnerKey_ != 0)
    {
        const auto ownerIt = liveInstances_.find(fxRackOwnerKey_);
        if (ownerIt == liveInstances_.end() || dynamic_cast<FxRackIoModule*>(ownerIt->second.get()) == nullptr)
        {
            fxRackOwnerKey_ = 0;
            fxRackChassisJson_.clear();
        }
    }

    for (auto& slot : textSlots_)
    {
        if (slot.instanceKey != 0 && liveInstances_.find(slot.instanceKey) == liveInstances_.end())
            slot = TextParamSlot{};
    }

    engine_.publishGraph(std::move(compiled));

    for (const auto& p : initialParams)
    {
        setParam(p.instanceKey, p.param, p.value);
    }
    return true;
}

} // namespace abd::axmod::dsp
