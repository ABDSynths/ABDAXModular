#include "PluginWrapper/IPluginEngine.h"

#include "DSP/Core/ModularSession.h"
#include "Core/AbdmMacroMapping.h"
#include "Generated/ModuleSpecs.gen.h"
#include "ModularPluginEngine.h"

#include <cmath>
#include <cstdio>
#include <cstdint>
#include <string>

namespace abd::axmod::dry {

[[nodiscard]] std::size_t ModularPluginEngine::getParamCount() const noexcept
{
    return 24;
}

[[nodiscard]] const abd::plugin::ParamDescriptor* ModularPluginEngine::getParamDescriptors() const noexcept
{
    static abd::plugin::ParamDescriptor descs[24];
    static bool initialized = false;
    if (!initialized)
    {
        for (int i = 0; i < 20; ++i)
        {
            descs[i].id = static_cast<std::uint32_t>(i);
            static char macroKey[24][16];
            static char macroName[24][16];
            std::snprintf(macroKey[i], sizeof(macroKey[i]), "macro_%d", i + 1);
            std::snprintf(macroName[i], sizeof(macroName[i]), "Macro %d", i + 1);
            descs[i].key = macroKey[i];
            descs[i].name = macroName[i];
            descs[i].module = "Macros";
            descs[i].minValue = 0.0f;
            descs[i].maxValue = 1.0f;
            descs[i].defaultValue = 0.0f;
            descs[i].flags = abd::plugin::kParamAutomatable;
        }
        descs[20].id = 20;
        descs[20].key = "master_level";
        descs[20].name = "Master Level";
        descs[20].module = "Output";
        descs[20].minValue = 0.0f;
        descs[20].maxValue = 1.0f;
        descs[20].defaultValue = 0.85f;
        descs[20].flags = abd::plugin::kParamAutomatable;
        descs[21].id = 21;
        descs[21].key = "pitch_bend";
        descs[21].name = "Pitch Bend";
        descs[21].module = "Output";
        descs[21].minValue = -1.0f;
        descs[21].maxValue = 1.0f;
        descs[21].defaultValue = 0.0f;
        descs[21].flags = abd::plugin::kParamAutomatable;
        descs[22].id = 22;
        descs[22].key = "mod_wheel";
        descs[22].name = "Mod Wheel";
        descs[22].module = "Output";
        descs[22].minValue = 0.0f;
        descs[22].maxValue = 1.0f;
        descs[22].defaultValue = 0.0f;
        descs[22].flags = abd::plugin::kParamAutomatable;
        descs[23].id = 23;
        descs[23].key = "diagnostic_440";
        descs[23].name = "Diagnostic 440 Hz";
        descs[23].module = "Output";
        descs[23].minValue = 0.0f;
        descs[23].maxValue = 1.0f;
        descs[23].defaultValue = 0.0f;
        descs[23].flags = abd::plugin::kParamAutomatable;
        initialized = true;
    }
    return descs;
}

[[nodiscard]] float ModularPluginEngine::getParamByIndex(std::uint32_t index) const noexcept
{
    return index < 24 ? paramValues_[index] : 0.0f;
}

void ModularPluginEngine::setParamByIndex(std::uint32_t index, float value) noexcept
{
    if (index >= 24) return;
    if (!std::isfinite(value)) value = 0.0f;
    paramValues_[index] = value;

    if (index < 20)
    {
        const auto target = macros_.getTarget(static_cast<std::size_t>(index));
        if (target.instanceKey != 0 && target.paramId != 0)
        {
            const auto* spec = core::findParamSpec(static_cast<spec::ParamId>(target.paramId));
            if (spec)
                session_.setParam(target.instanceKey, spec->id,
                                  core::denormalizeParam(*spec, value));
        }
    }
    else if (index == 20)
    {
        session_.setMasterLevel(value);
    }
    else if (index == 21)
    {
        session_.enqueuePitchBend(value);
    }
    else if (index == 22)
    {
        session_.enqueueModWheel(value);
    }
    else if (index == 23)
    {
        session_.setDiagnostic440(value >= 0.5f);
    }
}

[[nodiscard]] bool ModularPluginEngine::setParamByKey(std::string_view key, float value) noexcept
{
    for (std::uint32_t i = 0; i < 24; ++i)
    {
        const auto* descs = getParamDescriptors();
        if (descs[i].key && key == descs[i].key)
        {
            setParamByIndex(i, value);
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool ModularPluginEngine::getParamByKey(std::string_view key, float& outValue) const noexcept
{
    for (std::uint32_t i = 0; i < 24; ++i)
    {
        const auto* descs = getParamDescriptors();
        if (descs[i].key && key == descs[i].key)
        {
            outValue = paramValues_[i];
            return true;
        }
    }
    return false;
}

} // namespace abd::axmod::dry
