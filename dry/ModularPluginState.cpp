#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/PluginBridgeJson.h"
#include <choc/text/choc_JSON.h>

#include "DSP/Core/ModularSession.h"
#include "Core/AbdmSystemSettings.h"
#include "ModularPluginEngine.h"
#include "ModularPluginUtils.h"

#include <cmath>
#include <cstdint>
#include <sstream>
#include <string>
#include <string_view>

namespace abd::axmod::dry {

[[nodiscard]] std::string ModularPluginEngine::serializeStateJson() const 
{
    std::ostringstream os;
    os << "{\"version\":1,\"params\":{";
    bool first = true;
    for (std::uint32_t i = 0; i < 24; ++i)
    {
        const auto* descs = getParamDescriptors();
        if (!descs[i].key) continue;
        if (!first) os << ",";
        first = false;
        os << "\"" << jsonEscape(descs[i].key) << "\":" << paramValues_[i];
    }
    os << "},\"workingDirectory\":\"" << jsonEscape(settings_.workingDirectory) << "\"}";
    return os.str();
}

bool ModularPluginEngine::deserializeStateJson(std::string_view jsonText) 
{
    try
    {
        const auto root = choc::json::parse(jsonText);
        if (!root.isObject()) return false;
        if (root.hasObjectMember("params"))
        {
            const auto& p = root["params"];
            if (p.isObject())
            {
                for (std::uint32_t i = 0; i < 24; ++i)
                {
                    const auto* descs = getParamDescriptors();
                    if (descs[i].key && p.hasObjectMember(descs[i].key))
                    {
                        const float v = static_cast<float>(
                            p[descs[i].key].getWithDefault<double>(
                                static_cast<double>(paramValues_[i])));
                        setParamByIndex(i, v);
                    }
                }
            }
        }
        if (root.hasObjectMember("workingDirectory"))
        {
            const std::string wd = root["workingDirectory"].getWithDefault<std::string>("");
            if (!wd.empty())
            {
                settings_.workingDirectory = wd;
                core::AbdmSystemSettings::ensureWorkingDirScaffold(wd);
            }
        }
        return true;
    }
    catch (...) { return false; }
}

} // namespace abd::axmod::dry
