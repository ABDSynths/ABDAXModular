#pragma once
// ModularPluginGraphSync.h — Traduce syncGraph de WebUI a ModularSession::applyGraph (JUCE-free).
// Equivalente a AbdmAudioProcessor::syncGraphFromVar en Source/Plugin/PluginProcessor.cpp.
// Límite < 240 líneas.
#include "DSP/Core/ModularSession.h"
#include "Core/AbdmMacroMapping.h"
#include "Generated/ModuleSpecs.gen.h"
#include "ModularPluginUtils.h"

#include <choc/text/choc_JSON.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace abd::axmod::dry {

inline bool syncGraphFromJson(const choc::value::ValueView& payload,
                              dsp::ModularSession& session,
                              core::MacroTargetTable& macros) noexcept
{
    try
    {
        if (!payload.isObject() || !payload.hasObjectMember("nodes")) return false;
        const auto nodesVar = payload["nodes"];
        if (!nodesVar.isArray()) return false;

        std::vector<std::pair<std::uint32_t, spec::ModuleId>> moduleSpecs;
        moduleSpecs.reserve(nodesVar.size());
        std::vector<std::uint32_t> bypassedKeys;
        std::unordered_map<std::string, std::uint32_t> instanceIdToKey;

        for (std::uint32_t i = 0; i < nodesVar.size(); ++i)
        {
            const auto n = nodesVar[i];
            if (!n.isObject()) continue;
            const auto key = static_cast<std::uint32_t>(n["instanceKey"].getWithDefault<double>(0));
            const auto modEnum = static_cast<std::uint32_t>(n["moduleIdEnum"].getWithDefault<double>(0));
            if (key != 0 && modEnum < spec::kModules.size())
            {
                moduleSpecs.emplace_back(key, static_cast<spec::ModuleId>(modEnum));
                if (jsonBool(n, "bypassed", false))
                    bypassedKeys.push_back(key);
                if (n.hasObjectMember("instanceId"))
                {
                    const auto iid = n["instanceId"].getWithDefault<std::string>("");
                    if (!iid.empty()) instanceIdToKey[iid] = key;
                }
            }
        }

        auto routeKey = [&instanceIdToKey](std::string_view text, const choc::value::ValueView& val) -> std::uint32_t
        {
            if (val.isObject() && val.hasObjectMember("instanceKey"))
                return static_cast<std::uint32_t>(val["instanceKey"].getWithDefault<double>(0));
            if (!text.empty() && std::all_of(text.begin(), text.end(), [](unsigned char c) { return std::isdigit(c) != 0; }))
                return static_cast<std::uint32_t>(std::stoul(std::string(text)));
            const auto it = instanceIdToKey.find(std::string(text));
            return it != instanceIdToKey.end() ? it->second : 0u;
        };

        auto routeChannel = [](const choc::value::ValueView& val) -> std::uint16_t
        {
            if (!val.isObject() || !val.hasObjectMember("channel")) return 0;
            const auto ch = val["channel"];
            if (ch.isString())
            {
                std::string s = ch.getWithDefault<std::string>("");
                for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (s == "all" || s == "any" || s == "omni") return 0;
                if (!s.empty() && std::isdigit(static_cast<unsigned char>(s[0])))
                    return static_cast<std::uint16_t>(std::clamp(std::stoi(s), 0, 16));
                return 0;
            }
            return static_cast<std::uint16_t>(std::clamp(static_cast<int>(ch.getWithDefault<double>(0)), 0, 16));
        };

        auto routePortHash = [](const choc::value::ValueView& val) -> std::uint64_t
        {
            if (!val.isObject()) return 0;
            if (val.hasObjectMember("portHash"))
                return static_cast<std::uint64_t>(val["portHash"].getWithDefault<std::int64_t>(0));
            return dsp::hashPortId(val["portId"].getWithDefault<std::string>(""));
        };

        auto readBusPair = [](const choc::value::ValueView& val, std::uint8_t& chL, std::uint8_t& chR)
        {
            if (val.isObject() && val.hasObjectMember("channelPair") && val["channelPair"].isArray() && val["channelPair"].size() >= 2)
            {
                const auto pair = val["channelPair"];
                chL = static_cast<std::uint8_t>(std::clamp(static_cast<int>(pair[0].getWithDefault<double>(0)), 0, static_cast<int>(dsp::kMaxAudioChannels) - 1));
                chR = static_cast<std::uint8_t>(std::clamp(static_cast<int>(pair[1].getWithDefault<double>(1)), 0, static_cast<int>(dsp::kMaxAudioChannels) - 1));
                return;
            }
            const auto src = (val.isObject() && val.hasObjectMember("busPair") && val["busPair"].isObject()) ? val["busPair"] : val;
            if (src.isObject() && src.hasObjectMember("chL") && src.hasObjectMember("chR"))
            {
                chL = static_cast<std::uint8_t>(std::clamp(static_cast<int>(src["chL"].getWithDefault<double>(0)), 0, static_cast<int>(dsp::kMaxAudioChannels) - 1));
                chR = static_cast<std::uint8_t>(std::clamp(static_cast<int>(src["chR"].getWithDefault<double>(1)), 0, static_cast<int>(dsp::kMaxAudioChannels) - 1));
            }
        };

        std::vector<dsp::MidiRouteSpec> midiRoutes;
        std::vector<dsp::MidiRouteSpec> midiOutRoutes;
        std::vector<dsp::AudioBusPairSpec> audioBuses;

        auto addMidiRoute = [&](std::string_view keyText, const choc::value::ValueView& val)
        {
            const auto key = routeKey(keyText, val);
            if (key == 0) return;
            midiRoutes.push_back(dsp::MidiRouteSpec{key, routePortHash(val), routeChannel(val)});
        };
        auto addAudioPair = [&](std::string_view keyText, const choc::value::ValueView& val)
        {
            const auto key = routeKey(keyText, val);
            if (key == 0) return;
            std::uint8_t chL = 0, chR = 1;
            readBusPair(val, chL, chR);
            audioBuses.push_back(dsp::AudioBusPairSpec{key, chL, chR});
        };

        if (payload.hasObjectMember("routing") && payload["routing"].isObject())
        {
            const auto routingObj = payload["routing"];
            auto scanBucket = [&](std::string_view name, auto&& fn)
            {
                if (!routingObj.hasObjectMember(name) || !routingObj[name].isObject()) return;
                routingObj[name].visitObjectMembers([&](std::string_view memberName, const choc::value::ValueView& mv)
                {
                    if (mv.isObject()) fn(memberName, mv);
                });
            };
            scanBucket("midiInputs", addMidiRoute);
            scanBucket("midiOutputs", [&](std::string_view keyText, const choc::value::ValueView& val)
            {
                const auto key = routeKey(keyText, val);
                if (key == 0) return;
                midiOutRoutes.push_back(dsp::MidiRouteSpec{key, routePortHash(val), routeChannel(val)});
            });
            scanBucket("audioInputs", addAudioPair);
            scanBucket("audioOutputs", addAudioPair);
        }

        if (payload.hasObjectMember("midiRoutes") && payload["midiRoutes"].isArray())
        {
            const auto arr = payload["midiRoutes"];
            for (std::uint32_t i = 0; i < arr.size(); ++i)
                if (arr[i].isObject()) addMidiRoute(arr[i]["instanceId"].getWithDefault<std::string>(""), arr[i]);
        }
        if (payload.hasObjectMember("audioBuses") && payload["audioBuses"].isArray())
        {
            const auto arr = payload["audioBuses"];
            for (std::uint32_t i = 0; i < arr.size(); ++i)
                if (arr[i].isObject()) addAudioPair(arr[i]["instanceId"].getWithDefault<std::string>(""), arr[i]);
        }

        std::vector<dsp::GraphWireSpec> wires;
        if (payload.hasObjectMember("wires") && payload["wires"].isArray())
        {
            const auto arr = payload["wires"];
            wires.reserve(arr.size());
            for (std::uint32_t i = 0; i < arr.size(); ++i)
            {
                const auto w = arr[i];
                if (!w.isObject()) continue;
                wires.push_back(dsp::GraphWireSpec{
                    static_cast<std::uint32_t>(w["fromKey"].getWithDefault<double>(0)),
                    static_cast<std::uint16_t>(w["fromPort"].getWithDefault<double>(0)),
                    static_cast<std::uint32_t>(w["toKey"].getWithDefault<double>(0)),
                    static_cast<std::uint16_t>(w["toPort"].getWithDefault<double>(0)),
                    jsonBool(w, "normalled", false)});
            }
        }

        std::vector<dsp::SessionParamInit> initialParams;
        if (payload.hasObjectMember("params") && payload["params"].isArray())
        {
            const auto arr = payload["params"];
            initialParams.reserve(arr.size());
            for (std::uint32_t i = 0; i < arr.size(); ++i)
            {
                const auto p = arr[i];
                if (!p.isObject()) continue;
                const auto pid = static_cast<std::uint32_t>(p["paramId"].getWithDefault<double>(0));
                if (pid == 0 || pid > spec::kParams.size()) continue;
                initialParams.push_back(dsp::SessionParamInit{
                    static_cast<std::uint32_t>(p["instanceKey"].getWithDefault<double>(0)),
                    static_cast<spec::ParamId>(pid),
                    static_cast<float>(p["value"].getWithDefault<double>(0.0))});
            }
        }

        const auto audioInKey = static_cast<std::uint32_t>(payload["audioInKey"].getWithDefault<double>(0));
        const auto audioOutKey = static_cast<std::uint32_t>(payload["audioOutKey"].getWithDefault<double>(0));

        if (!session.applyGraph(moduleSpecs, wires, initialParams, audioInKey, audioOutKey,
                                midiRoutes, audioBuses, midiOutRoutes, bypassedKeys))
            return false;

        if (payload.hasObjectMember("fxRack") && payload["fxRack"].isObject())
        {
            const auto fxRack = payload["fxRack"];
            std::uint32_t ownerKey = fxRack.hasObjectMember("ownerInstanceKey")
                ? static_cast<std::uint32_t>(fxRack["ownerInstanceKey"].getWithDefault<double>(0)) : 0u;
            if (ownerKey == 0 && fxRack.hasObjectMember("ownerInstanceId"))
            {
                const auto it = instanceIdToKey.find(fxRack["ownerInstanceId"].getWithDefault<std::string>(""));
                if (it != instanceIdToKey.end()) ownerKey = it->second;
            }
            if (ownerKey != 0 && fxRack.hasObjectMember("chassis") && fxRack["chassis"].isObject())
                session.setFxRackChassis(ownerKey, choc::json::toString(fxRack["chassis"], false));
            else
                session.clearFxRackChassis();
        }
        else
        {
            session.clearFxRackChassis();
        }

        if (payload.hasObjectMember("textParams") && payload["textParams"].isArray())
        {
            const auto arr = payload["textParams"];
            for (std::uint32_t i = 0; i < arr.size(); ++i)
            {
                const auto tp = arr[i];
                if (!tp.isObject()) continue;
                const auto key = static_cast<std::uint32_t>(tp["instanceKey"].getWithDefault<double>(0));
                const auto tpid = static_cast<std::uint16_t>(tp["textParamId"].getWithDefault<double>(0));
                const std::string text = tp["text"].getWithDefault<std::string>("");
                if (key != 0) session.setTextParam(key, static_cast<spec::TextParamId>(tpid), text.c_str());
            }
        }

        if (payload.hasObjectMember("macros") && payload["macros"].isArray())
        {
            macros.clearAll();
            const auto arr = payload["macros"];
            for (std::uint32_t i = 0; i < arr.size(); ++i)
            {
                const auto m = arr[i];
                if (!m.isObject()) continue;
                const int idx = static_cast<int>(m["macroIndex"].getWithDefault<double>(0));
                if (idx < 1 || idx > static_cast<int>(core::kMacroCount)) continue;
                const auto key = static_cast<std::uint32_t>(m["instanceKey"].getWithDefault<double>(0));
                const auto pid = static_cast<std::uint32_t>(m["paramId"].getWithDefault<double>(0));
                const float norm = m.hasObjectMember("norm01")
                    ? static_cast<float>(m["norm01"].getWithDefault<double>(-1.0)) : -1.0f;
                macros.setTarget(static_cast<std::size_t>(idx - 1), key, static_cast<std::uint16_t>(pid));
                if (key != 0 && pid != 0 && norm >= 0.0f)
                {
                    if (const auto* s = core::findParamSpec(static_cast<spec::ParamId>(pid)))
                        session.setParam(key, s->id, core::denormalizeParam(*s, norm));
                }
            }
        }

        session.reclaimRetired();
        return true;
    }
    catch (...) { return false; }
}

} // namespace abd::axmod::dry
