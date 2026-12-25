#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/PluginBridgeJson.h"
#include <choc/text/choc_JSON.h>

#include "DSP/Core/ModularSession.h"
#include "ModularPluginEngine.h"
#include "ModularPluginUtils.h"
#include "ModularPluginWorkingDir.h"

#include <string>
#include <string_view>
#include <vector>

namespace abd::axmod::dry {

std::string ModularPluginEngine::handleCustomBridgeCall(std::string_view method,
                                                        std::string_view argsJson)
{
    choc::value::Value args;
    bool parsed = false;
    try
    {
        if (!argsJson.empty()) { args = choc::json::parse(argsJson); parsed = true; }
    }
    catch (...) { parsed = false; }

    std::string directResult;
    if (parsed && dry::handleJuceInvokeMethod(method, args, directResult))
    {
        writeDryDiagLog("invoke", method);
        return directResult;
    }

    if (method == "__juce__invoke")
    {
        if (!parsed || !args.isObject()) return "{}";
        const std::string name = args["name"].getWithDefault<std::string>("");
        std::string resultJson;
        if (dry::handleJuceInvokeMethod(name, args["params"], resultJson))
        {
            writeDryDiagLog("invoke", name);
            return resultJson;
        }
        return "{}";
    }

    if (method == "abdmEvent")
    {
        if (!parsed || !args.isObject())
        {
            writeDryDiagLog("abdmEvent", "parse_error");
            return "{}";
        }
        const std::string type = args["type"].getWithDefault<std::string>("");
        if (type != "setParam" && type != "setMacroValue")
            writeDryDiagLog("abdmEvent", type);

        std::vector<std::string> events;
        auto pushMidi = [this](int cmdType, int note, float velocity01, int controller, float value) {
            uiQueue_.push({ cmdType, note, velocity01, controller, value });
        };
        if (bridge_.handleAbdmEvent(type, args, events, pushMidi))
            return wrapEvents(events);
        writeDryDiagLog("abdmEvent", "unhandled=" + type);
        return "{}";
    }
    return "{}";
}

[[nodiscard]] std::string ModularPluginEngine::getTelemetryJson() const
{
    std::vector<float> scope(128, 0.0f);
    const std::size_t scopeCount = session_.readScope(scope.data(), scope.size());
    scope.resize(scopeCount);

    std::vector<std::uint32_t> cpuKeys;
    std::vector<float> cpuPcts;
    if (session_.isCpuMeterEnabled())
    {
        cpuKeys.resize(256);
        cpuPcts.resize(256);
        const std::size_t cpuCount = session_.readNodeCpu(cpuKeys.data(), cpuPcts.data(), 256);
        cpuKeys.resize(cpuCount);
        cpuPcts.resize(cpuCount);
    }

    const auto probe = session_.readSignalProbe();
    return bridge_.telemetryJson(lastPeak_, scope, session_.totalCpuPct(), cpuKeys, cpuPcts,
                                 probe, session_.isSignalProbeActive(),
                                 session_.isCpuMeterEnabled());
}

} // namespace abd::axmod::dry
