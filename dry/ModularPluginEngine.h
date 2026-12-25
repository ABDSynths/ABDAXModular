#pragma once
// ModularPluginEngine.h — Declaración de la clase del adaptador IPluginEngine.
// Límite < 280 líneas.
#include "PluginWrapper/IPluginEngine.h"
#include "PluginWrapper/SpscQueue.h"

#include "DSP/Core/ModularSession.h"
#include "Core/AbdmMacroMapping.h"
#include "Core/AbdmSystemSettings.h"
#include "ModularPluginBridge.h"

#include <array>
#include <atomic>
#include <cstdint>

namespace abd::axmod::dry {

struct UiCommand {
    int type;          // 0=noteOn,1=noteOff,2=allNotesOff,3=pitchBend,4=modWheel,5=cc
    int note{0};
    float velocity01{0.0f};
    int controller{0};
    float value{0.0f};
};

class ModularPluginEngine final : public abd::plugin::IPluginEngine
{
public:
    ModularPluginEngine();
    ~ModularPluginEngine() override = default;

    void prepare(double sampleRate, int maxBlockSize) noexcept override;
    void reset() noexcept override;

    [[nodiscard]] const char* getEngineTypeId() const noexcept override;
    [[nodiscard]] const char* getEngineDisplayName() const noexcept override;
    [[nodiscard]] bool supportsDrumMode() const noexcept override;

    [[nodiscard]] const abd::engines::EngineControlInputDescriptor* getControlInputDescriptors(
        std::size_t& outCount) const noexcept override;
    void setControlInputs(const float*, std::size_t) noexcept override;
    void clearControlInputs() noexcept override;

    void setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept override;

    void noteOn(int midiNote, float velocity01, float accent = 0.0f) noexcept override;
    void noteOff(int midiNote) noexcept override;
    void allNotesOff() noexcept override;
    void setSustainPedal(bool down) noexcept override;

    void handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept override;

    [[nodiscard]] bool renderBlock(float* outL, float* outR, int numSamples) noexcept override;

    [[nodiscard]] std::size_t getParamCount() const noexcept override;
    [[nodiscard]] const abd::plugin::ParamDescriptor* getParamDescriptors() const noexcept override;
    [[nodiscard]] float getParamByIndex(std::uint32_t index) const noexcept override;
    void setParamByIndex(std::uint32_t index, float value) noexcept override;
    [[nodiscard]] bool setParamByKey(std::string_view key, float value) noexcept override;
    [[nodiscard]] bool getParamByKey(std::string_view key, float& outValue) const noexcept override;

    [[nodiscard]] std::string serializeStateJson() const override;
    bool deserializeStateJson(std::string_view jsonText) override;

    [[nodiscard]] std::uint32_t getLatencySamples() const noexcept override;
    [[nodiscard]] std::uint32_t getTailSamples() const noexcept override;

    std::string handleCustomBridgeCall(std::string_view method,
                                       std::string_view argsJson) override;
    [[nodiscard]] std::string getTelemetryJson() const override;

    void pushUiCommand(const UiCommand& cmd) noexcept { uiQueue_.push(cmd); }

private:
    dsp::ModularSession session_;
    core::MacroTargetTable macros_;
    core::AbdmSystemSettings settings_;
    dry::ModularPluginBridge bridge_{session_, macros_, settings_};
    double sampleRate_ { 48000.0 };
    float paramValues_[24] {};
    float lastPeak_ { 0.0f };
    abd::plugin::SpscQueue<UiCommand, 256> uiQueue_;
};

} // namespace abd::axmod::dry
