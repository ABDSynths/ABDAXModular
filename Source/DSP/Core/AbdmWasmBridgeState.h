#pragma once

#include "Core/ModularSession.h"
#include "Generated/ModuleSpecs.gen.h"

#include <utility>
#include <vector>

namespace abd::axmod::wasm_detail {

struct BridgeState
{
    dsp::ModularSession session{};
    std::vector<std::pair<std::uint32_t, spec::ModuleId>> pendingModules{};
    std::vector<dsp::GraphWireSpec> pendingWires{};
    std::vector<dsp::MidiRouteSpec> pendingMidiRoutes{};
    std::vector<dsp::MidiRouteSpec> pendingMidiOutRoutes{};
    std::vector<dsp::AudioBusPairSpec> pendingAudioBuses{};
    std::vector<std::uint32_t> pendingBypassedKeys{};
};

inline BridgeState& bridgeState() noexcept
{
    static BridgeState s;
    return s;
}

} // namespace abd::axmod::wasm_detail
