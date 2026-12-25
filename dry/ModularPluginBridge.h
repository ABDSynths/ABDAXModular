#pragma once
// ModularPluginBridge.h — Puente WebUI para ABDModular (JUCE-free, choc::json).
// Maneja mensajes 'abdmEvent' y '__juce__invoke' desde BridgeNative.mjs.
// Límite < 280 líneas.
#include "DSP/Core/ModularSession.h"
#include "Core/AbdmMacroMapping.h"
#include "Core/AbdmSystemSettings.h"
#include "Generated/ModuleSpecs.gen.h"
#include "PluginWrapper/PluginBridgeJson.h"
#include <choc/text/choc_JSON.h>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace abd::axmod::dry {

class ModularPluginBridge {
public:
    ModularPluginBridge(dsp::ModularSession& session,
                        core::MacroTargetTable& macros,
                        core::AbdmSystemSettings& settings)
        : session_(session), macros_(macros), settings_(settings) {}

    // Devuelve true si se manejó. Rellena outEvents con payloads __abdEvents.
    // pushMidi se llama para comandos de nota/bend/CC (van a SpscQueue del adaptador).
    using PushMidi = std::function<void(int type, int note, float velocity01, int controller, float value)>;
    bool handleAbdmEvent(std::string_view type, const choc::value::ValueView& args,
                         std::vector<std::string>& outEvents,
                         PushMidi pushMidi) noexcept;

    // Maneja __juce__invoke (WorkingDir RPCs). Devuelve true si se manejó.
    bool handleJuceInvoke(std::string_view name, const choc::value::ValueView& params,
                          std::string& outResultJson) noexcept;

    // Telemetría 30 Hz: devuelve payload __abdEvents con type:"telemetry".
    std::string telemetryJson(float rms, const std::vector<float>& scope,
                              float cpuTotal, const std::vector<std::uint32_t>& cpuKeys,
                              const std::vector<float>& cpuPcts,
                              const dsp::SignalProbeSnapshot& probe,
                              bool probeActive, bool cpuMeterEnabled) const noexcept;

    // hostInfo inicial (uiReady).
    std::string hostInfoJson(double sampleRate, bool standalone) const noexcept;

    // systemSettings inicial.
    std::string systemSettingsJson() const noexcept;

    // Envuelve varios eventos en un solo payload __abdEvents.
    static std::string wrapEvents(const std::vector<std::string>& events) noexcept;

private:
    dsp::ModularSession& session_;
    core::MacroTargetTable& macros_;
    core::AbdmSystemSettings& settings_;
};

} // namespace abd::axmod::dry
