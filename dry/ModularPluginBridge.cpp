#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/PluginBridgeJson.h"
#include <choc/text/choc_JSON.h>

#include "DSP/Core/ModularSession.h"
#include "ModularPluginBridge.h"
#include "ModularPluginGraphSync.h"
#include "ModularPluginUtils.h"
#include "ModularPluginWorkingDir.h"

#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace abd::axmod::dry {

bool ModularPluginBridge::handleAbdmEvent(std::string_view type, const choc::value::ValueView& args,
                                          std::vector<std::string>& outEvents,
                                          PushMidi pushMidi) noexcept
{
    auto emit = [&](std::string_view json) { outEvents.emplace_back(json); };

    if (type == "uiReady") {
        session_.reclaimRetired();
        emit(hostInfoJson(session_.sampleRate(), true));
        emit(systemSettingsJson());
        return true;
    }
    if (type == "noteOn") {
        const int note = static_cast<int>(args["note"].getWithDefault<double>(60));
        float vel = static_cast<float>(args["velocity"].getWithDefault<double>(0.85));
        if (vel > 1.0f) vel /= 127.0f;
        if (pushMidi) pushMidi(0, note, vel, 0, 0.0f);
        return true;
    }
    if (type == "noteOff") {
        if (pushMidi) pushMidi(1, static_cast<int>(args["note"].getWithDefault<double>(60)), 0.0f, 0, 0.0f);
        return true;
    }
    if (type == "allNotesOff") {
        if (pushMidi) pushMidi(2, 0, 0.0f, 0, 0.0f);
        return true;
    }
    if (type == "pitchBend") {
        if (pushMidi) pushMidi(3, 0, 0.0f, 0, static_cast<float>(args["value"].getWithDefault<double>(0.0)));
        return true;
    }
    if (type == "modWheel") {
        if (pushMidi) pushMidi(4, 0, 0.0f, 0, static_cast<float>(args["value"].getWithDefault<double>(0.0)));
        return true;
    }
    if (type == "setParam") {
        const auto key = static_cast<std::uint32_t>(args["instanceKey"].getWithDefault<double>(0));
        const auto pid = static_cast<std::uint32_t>(args["paramId"].getWithDefault<double>(0));
        const float value = static_cast<float>(args["value"].getWithDefault<double>(0.0));
        session_.setParam(key, static_cast<spec::ParamId>(pid), value);
        return true;
    }
    if (type == "setTextParam") {
        const auto key = static_cast<std::uint32_t>(args["instanceKey"].getWithDefault<double>(0));
        const auto tpid = static_cast<std::uint16_t>(args["textParamId"].getWithDefault<double>(0));
        const std::string text = args["text"].getWithDefault<std::string>("");
        session_.setTextParam(key, static_cast<spec::TextParamId>(tpid), text.c_str());
        return true;
    }
    if (type == "syncGraph") {
        return syncGraphFromJson(args, session_, macros_);
    }
    if (type == "setTransport") {
        const double bpm = args["bpm"].getWithDefault<double>(120.0);
        const bool playing = jsonBool(args, "playing", false);
        session_.setTransport(bpm > 0.0 ? bpm : 120.0, playing);
        return true;
    }
    if (type == "assignMacro") {
        const int idx = static_cast<int>(args["macroIndex"].getWithDefault<double>(0));
        if (idx >= 1 && idx <= static_cast<int>(core::kMacroCount)) {
            const auto key = static_cast<std::uint32_t>(args["instanceKey"].getWithDefault<double>(0));
            const auto pid = static_cast<std::uint32_t>(args["paramId"].getWithDefault<double>(0));
            const float norm = args.hasObjectMember("norm01")
                ? static_cast<float>(args["norm01"].getWithDefault<double>(-1.0)) : -1.0f;
            macros_.setTarget(static_cast<std::size_t>(idx - 1), key, static_cast<std::uint16_t>(pid));
            if (key != 0 && pid != 0 && norm >= 0.0f) {
                if (const auto* s = core::findParamSpec(static_cast<spec::ParamId>(pid)))
                    session_.setParam(key, s->id, core::denormalizeParam(*s, norm));
            }
        }
        return true;
    }
    if (type == "setMacroValue") {
        const int idx = static_cast<int>(args["macroIndex"].getWithDefault<double>(0));
        if (idx >= 1 && idx <= static_cast<int>(core::kMacroCount)) {
            const float norm = static_cast<float>(args["norm01"].getWithDefault<double>(0.0));
            const auto target = macros_.getTarget(static_cast<std::size_t>(idx - 1));
            if (target.instanceKey != 0 && target.paramId != 0) {
                if (const auto* s = core::findParamSpec(static_cast<spec::ParamId>(target.paramId)))
                    session_.setParam(target.instanceKey, s->id, core::denormalizeParam(*s, norm));
            }
        }
        return true;
    }
    if (type == "setDiagnostic440") {
        session_.setDiagnostic440(jsonBool(args, "enabled", false));
        return true;
    }
    if (type == "setCpuMeter") {
        session_.setCpuMeterEnabled(jsonBool(args, "enabled", false));
        return true;
    }
    if (type == "setSignalProbeTarget") {
        const auto key = static_cast<std::uint32_t>(args["instanceKey"].getWithDefault<double>(0));
        const int rawPort = static_cast<int>(args["portIndex"].getWithDefault<double>(0));
        const auto port = static_cast<std::uint16_t>(rawPort > 0 ? rawPort : 0);
        const bool input = args["direction"].getWithDefault<std::string>("in") != "out";
        session_.setSignalProbeTarget(key, port, input);
        return true;
    }
    if (type == "clearTarget") {
        session_.clearTarget();
        return true;
    }
    if (type == "setModuleSample") {
        const auto key = static_cast<std::uint32_t>(args["instanceKey"].getWithDefault<double>(0));
        const double sr = args["sampleRate"].getWithDefault<double>(48000.0);
        const std::string leftB64 = args["leftB64"].getWithDefault<std::string>("");
        const std::string rightB64 = args["rightB64"].getWithDefault<std::string>("");
        if (leftB64.empty()) return true;
        const std::string leftBytes = base64Decode(leftB64);
        if (leftBytes.size() < sizeof(float)) return true;
        const std::size_t frames = leftBytes.size() / sizeof(float);
        const float* leftPtr = reinterpret_cast<const float*>(leftBytes.data());
        std::string rightBytes;
        const float* rightPtr = nullptr;
        if (!rightB64.empty()) {
            rightBytes = base64Decode(rightB64);
            if (rightBytes.size() == leftBytes.size())
                rightPtr = reinterpret_cast<const float*>(rightBytes.data());
        }
        session_.setModuleSample(key, leftPtr, rightPtr, frames,
                                 sr > 1000.0 ? sr : 48000.0);
        return true;
    }
    if (type == "updateSystemSettings") {
        if (args.hasObjectMember("workingDirectory"))
            settings_.workingDirectory = args["workingDirectory"].getWithDefault<std::string>("");
        if (args.hasObjectMember("locale"))
            settings_.locale = args["locale"].getWithDefault<std::string>("es");
        if (args.hasObjectMember("colorScheme"))
            settings_.colorScheme = args["colorScheme"].getWithDefault<std::string>("dark");
        if (settings_.locale != "es" && settings_.locale != "en") settings_.locale = "es";
        if (settings_.colorScheme != "dark" && settings_.colorScheme != "light") settings_.colorScheme = "dark";
        if (!settings_.workingDirectory.empty())
            core::AbdmSystemSettings::ensureWorkingDirScaffold(settings_.workingDirectory);
        settings_.saveToDisk();
        emit(systemSettingsJson());
        return true;
    }
    if (type == "refreshMidiDevices") {
        emit(hostInfoJson(session_.sampleRate(), true));
        return true;
    }
    if (type == "selectMidiInput") {
        return true;
    }
    if (type == "chooseWorkingDir") {
        emit(systemSettingsJson());
        return true;
    }
    return false;
}

std::string ModularPluginBridge::hostInfoJson(double sampleRate, bool standalone) const noexcept
{
    std::ostringstream os;
    os << "{"
       << "\"type\":\"hostInfo\","
       << "\"mode\":\"native\","
       << "\"standalone\":" << (standalone ? "true" : "false") << ","
       << "\"sampleRate\":" << (sampleRate > 0.0 ? sampleRate : 48000.0) << ","
       << "\"apvtsMacros\":" << static_cast<double>(core::kMacroCount) << ","
       << "\"midiInputs\":[],"
       << "\"midiOutputs\":[]"
       << "}";
    return os.str();
}

std::string ModularPluginBridge::systemSettingsJson() const noexcept
{
    std::ostringstream os;
    os << "{"
       << "\"type\":\"systemSettings\","
       << "\"workingDirectory\":\"" << jsonEscape(settings_.workingDirectory) << "\","
       << "\"locale\":\"" << jsonEscape(settings_.locale) << "\","
       << "\"colorScheme\":\"" << jsonEscape(settings_.colorScheme) << "\""
       << "}";
    return os.str();
}

std::string ModularPluginBridge::telemetryJson(float rms, const std::vector<float>& scope,
                                              float cpuTotal, const std::vector<std::uint32_t>& cpuKeys,
                                              const std::vector<float>& cpuPcts,
                                              const dsp::SignalProbeSnapshot& probe,
                                              bool probeActive, bool cpuMeterEnabled) const noexcept
{
    std::ostringstream os;
    os << "{"
       << "\"type\":\"telemetry\","
       << "\"rms\":" << static_cast<double>(rms) << ","
       << "\"scope\":[";

    for (std::size_t i = 0; i < scope.size(); ++i) {
        if (i > 0) os << ",";
        os << static_cast<double>(scope[i]);
    }
    os << "]";

    if (cpuMeterEnabled && !cpuKeys.empty()) {
        os << ",\"cpuTotal\":" << static_cast<double>(cpuTotal) << ",\"cpuNodes\":[";
        for (std::size_t i = 0; i < cpuKeys.size(); ++i) {
            if (i > 0) os << ",";
            os << "{\"key\":" << static_cast<double>(cpuKeys[i])
               << ",\"pct\":" << static_cast<double>(cpuPcts[i]) << "}";
        }
        os << "]";
    }
    if (probeActive && probe.valid) {
        os << ",\"signalProbe\":{\"value\":" << static_cast<double>(probe.value)
           << ",\"peak\":" << static_cast<double>(probe.peak)
           << ",\"activeChannels\":" << static_cast<double>(probe.activeChannels)
           << ",\"valid\":true}";
    }
    os << "}";
    return "{\"__abdEvents\":[{\"event\":\"onNativeTelemetry\",\"data\":" + os.str() + "}]}";
}

} // namespace abd::axmod::dry
