#include "ModularPluginEngine.h"
#include "ModularPluginUtils.h"

#include <algorithm>
#include <string>
#include <string_view>

namespace abd::axmod::dry {

ModularPluginEngine::ModularPluginEngine()
{
    paramValues_[20] = 0.85f;
    settings_.loadFromDisk();
    if (!settings_.workingDirectory.empty())
        core::AbdmSystemSettings::ensureWorkingDirScaffold(settings_.workingDirectory);

    session_.prepare(48000.0, 512);
    session_.loadDefaultClassicMonoBass();
    session_.setMasterLevel(0.85f);

    writeDryDiagLog("init", "session ready");
}

void ModularPluginEngine::prepare(double sampleRate, int maxBlockSize) noexcept
{
    sampleRate_ = sampleRate > 100.0 ? sampleRate : 48000.0;
    session_.prepare(sampleRate_, static_cast<std::uint32_t>(std::max(1, maxBlockSize)));
}

void ModularPluginEngine::reset() noexcept { session_.reset(); }

const char* ModularPluginEngine::getEngineTypeId() const noexcept { return "abdmodular"; }
const char* ModularPluginEngine::getEngineDisplayName() const noexcept { return "ABDModular"; }
bool ModularPluginEngine::supportsDrumMode() const noexcept { return false; }

const abd::engines::EngineControlInputDescriptor* ModularPluginEngine::getControlInputDescriptors(
    std::size_t& outCount) const noexcept
{
    outCount = 0;
    return nullptr;
}
void ModularPluginEngine::setControlInputs(const float*, std::size_t) noexcept {}
void ModularPluginEngine::clearControlInputs() noexcept {}

void ModularPluginEngine::setTransportContext(const abd::engines::EngineTransportContext& ctx) noexcept
{
    if (ctx.bpm > 10.0)
        session_.setTransport(ctx.bpm, true);
}

void ModularPluginEngine::noteOn(int midiNote, float velocity01, float /*accent*/) noexcept
{
    session_.dispatchRealtimeNoteOn(std::clamp(midiNote, 0, 127),
                                    std::clamp(velocity01, 0.0f, 1.0f));
}
void ModularPluginEngine::noteOff(int midiNote) noexcept
{
    session_.dispatchRealtimeNoteOff(std::clamp(midiNote, 0, 127));
}
void ModularPluginEngine::allNotesOff() noexcept { session_.dispatchRealtimeAllNotesOff(); }
void ModularPluginEngine::setSustainPedal(bool /*down*/) noexcept {}

void ModularPluginEngine::handleRawMidi(const std::uint8_t* data, std::size_t size) noexcept
{
    if (!data || size < 1 || size > 3) return;
    const uint8_t status = data[0] & 0xF0;
    const int ch = static_cast<int>((data[0] & 0x0F) + 1);
    if (status == 0x80 || (status == 0x90 && size >= 3 && data[2] == 0))
        session_.dispatchRealtimeNoteOff(data[1], 0, static_cast<std::uint16_t>(ch));
    else if (status == 0x90 && size >= 3)
        session_.dispatchRealtimeNoteOn(data[1], data[2] / 127.0f, 0,
                                        static_cast<std::uint16_t>(ch));
    else if (status == 0xB0 && size >= 3)
        session_.dispatchRealtimeControlChange(data[1], data[2] / 127.0f, 0,
                                               static_cast<std::uint16_t>(ch));
    else if (status == 0xE0 && size >= 3)
    {
        const int raw = static_cast<int>(data[1]) | (static_cast<int>(data[2]) << 7);
        const float bend = (static_cast<float>(raw) - 8192.0f) / 8192.0f;
        session_.dispatchRealtimePitchBend(bend, 0, static_cast<std::uint16_t>(ch));
    }
}

bool ModularPluginEngine::renderBlock(float* outL, float* outR, int numSamples) noexcept
{
    if (!outL || numSamples <= 0) return true;
    float* right = outR ? outR : outL;

    UiCommand cmd {};
    while (uiQueue_.pop(cmd))
    {
        if (cmd.type == 0)
            session_.dispatchRealtimeNoteOn(cmd.note, cmd.velocity01, 0, 1);
        else if (cmd.type == 1)
            session_.dispatchRealtimeNoteOff(cmd.note, 0, 1);
        else if (cmd.type == 2)
            session_.dispatchRealtimeAllNotesOff();
        else if (cmd.type == 3)
            session_.dispatchRealtimePitchBend(cmd.value, 0, 1);
        else if (cmd.type == 4)
            session_.dispatchRealtimeModWheel(cmd.value, 0, 1);
        else if (cmd.type == 5)
            session_.dispatchRealtimeControlChange(cmd.controller, cmd.value, 0, 1);
    }

    float* outs[2] = { outL, right };
    session_.beginAudioCallback();
    session_.processBlock(nullptr, 0, outs, 2, static_cast<std::uint32_t>(numSamples));
    session_.endAudioCallback();

    lastPeak_ = session_.peakRms();
    return lastPeak_ > 0.001f;
}

std::uint32_t ModularPluginEngine::getLatencySamples() const noexcept { return 0; }
std::uint32_t ModularPluginEngine::getTailSamples() const noexcept { return 0; }

} // namespace abd::axmod::dry

namespace abd::plugin {

const PluginDescriptor& getPluginDescriptor()
{
    static const PluginDescriptor desc {
        "com.abdsynths.abdmodular",
        "ABDModular",
        "ABD Synths",
        "https://abdsynths.com",
        "1.0.0",
        "ABDModular Modular Synthesizer",
        'MODU',
        1280,
        800,
        true,
        true,
        0,
    };
    return desc;
}

std::unique_ptr<IPluginEngine> createPluginEngine()
{
    return std::make_unique<abd::axmod::dry::ModularPluginEngine>();
}

} // namespace abd::plugin
