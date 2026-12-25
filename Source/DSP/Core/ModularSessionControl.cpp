#include "Core/ModularSession.h"

#include <algorithm>
#include <cstring>

namespace abd::axmod::dsp {

bool ModularSession::setParam(std::uint32_t instanceKey, spec::ParamId param, float value) noexcept
{
    const auto idx = static_cast<std::uint16_t>(param);
    if (idx == 0 || idx > spec::kParams.size()) return false;
    return engine_.pushParamChange(instanceKey, param, value);
}

void ModularSession::setMasterLevel(float level01) noexcept
{
    const auto outKey = audioOutKey_.load(std::memory_order_relaxed);
    if (outKey != 0)
    {
        engine_.pushParamChange(outKey, spec::ParamId::audio_out_level, std::clamp(level01, 0.0f, 1.0f));
    }
}

void ModularSession::setTransport(double bpm, bool playing) noexcept
{
    engine_.setTransport(bpm, playing);
}

void ModularSession::setDiagnostic440(bool enabled) noexcept
{
    diagnostic440_.store(enabled, std::memory_order_relaxed);
}

bool ModularSession::pushControlEvent(const MidiEvent& ev) noexcept
{
    const std::size_t w = controlWriteIdx_.load(std::memory_order_relaxed);
    const std::size_t r = controlReadIdx_.load(std::memory_order_acquire);
    if ((w - r) >= kControlQueueCap) return false;

    controlQueue_[w & kControlQueueMask] = ev;
    controlWriteIdx_.store(w + 1, std::memory_order_release);
    return true;
}

void ModularSession::drainControlEvents() noexcept
{
    std::size_t r = controlReadIdx_.load(std::memory_order_relaxed);
    const std::size_t w = controlWriteIdx_.load(std::memory_order_acquire);
    while (r != w)
    {
        engine_.dispatchMidiEvent(controlQueue_[r & kControlQueueMask]);
        ++r;
    }
    controlReadIdx_.store(r, std::memory_order_release);
}

bool ModularSession::enqueueNoteOn(int midiNote, float velocity01, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    return pushControlEvent(MidiEvent{
        MidiEvent::Kind::noteOn,
        std::clamp(midiNote, 0, 127),
        0,
        std::clamp(velocity01, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

bool ModularSession::enqueueNoteOff(int midiNote, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    return pushControlEvent(MidiEvent{
        MidiEvent::Kind::noteOff,
        std::clamp(midiNote, 0, 127),
        0,
        0.0f,
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

bool ModularSession::enqueueAllNotesOff() noexcept
{
    return pushControlEvent(MidiEvent{});
}

bool ModularSession::enqueuePitchBend(float normalizedMinus1To1, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    return pushControlEvent(MidiEvent{
        MidiEvent::Kind::pitchBend,
        0,
        0,
        std::clamp(normalizedMinus1To1, -1.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

bool ModularSession::enqueueModWheel(float normalized0To1, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    return pushControlEvent(MidiEvent{
        MidiEvent::Kind::modWheel,
        0,
        1,
        std::clamp(normalized0To1, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

bool ModularSession::enqueueControlChange(int controller, float value01, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    return pushControlEvent(MidiEvent{
        MidiEvent::Kind::controlChange,
        0,
        std::clamp(controller, 0, 127),
        std::clamp(value01, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::dispatchRealtimeNoteOn(int midiNote, float velocity01, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{
        MidiEvent::Kind::noteOn,
        std::clamp(midiNote, 0, 127),
        0,
        std::clamp(velocity01, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::dispatchRealtimeNoteOff(int midiNote, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{
        MidiEvent::Kind::noteOff,
        std::clamp(midiNote, 0, 127),
        0,
        0.0f,
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::dispatchRealtimeAllNotesOff() noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{});
}

void ModularSession::dispatchRealtimePitchBend(float normalizedMinus1To1, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{
        MidiEvent::Kind::pitchBend,
        0,
        0,
        std::clamp(normalizedMinus1To1, -1.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::dispatchRealtimeModWheel(float normalized0To1, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{
        MidiEvent::Kind::modWheel,
        0,
        1,
        std::clamp(normalized0To1, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::dispatchRealtimeControlChange(int controller, float value01, std::uint64_t portHash, std::uint16_t channel) noexcept
{
    engine_.dispatchMidiEvent(MidiEvent{
        MidiEvent::Kind::controlChange,
        0,
        std::clamp(controller, 0, 127),
        std::clamp(value01, 0.0f, 1.0f),
        portHash,
        std::min<std::uint16_t>(channel, 16)});
}

void ModularSession::copyTextParam(char* dst, std::size_t capacity, const char* src) noexcept
{
    if (dst == nullptr || capacity == 0) return;
    std::size_t n = 0;
    if (src != nullptr)
    {
        while (n + 1 < capacity && src[n] != '\0') ++n;
        if (n > 0) std::memcpy(dst, src, n);
    }
    dst[n] = '\0';
}

ModularSession::TextParamSlot* ModularSession::findTextSlot(std::uint32_t instanceKey, spec::TextParamId param) noexcept
{
    for (auto& slot : textSlots_)
    {
        if (slot.instanceKey == instanceKey && slot.param == param) return &slot;
    }
    return nullptr;
}

const ModularSession::TextParamSlot* ModularSession::findTextSlot(std::uint32_t instanceKey, spec::TextParamId param) const noexcept
{
    for (const auto& slot : textSlots_)
    {
        if (slot.instanceKey == instanceKey && slot.param == param) return &slot;
    }
    return nullptr;
}

bool ModularSession::setTextParam(std::uint32_t instanceKey, spec::TextParamId param, const char* text) noexcept
{
    if (instanceKey == 0 || text == nullptr) return false;
    const auto index = static_cast<std::size_t>(param);
    if (index == 0 || index > spec::kTextParams.size()) return false;
    const auto& textSpec = spec::kTextParams[index - 1];
    const auto it = liveInstances_.find(instanceKey);
    if (it == liveInstances_.end() || !it->second || it->second->id() != textSpec.module) return false;

    auto* slot = findTextSlot(instanceKey, param);
    if (slot == nullptr)
    {
        for (auto& candidate : textSlots_)
        {
            if (candidate.instanceKey == 0) { slot = &candidate; break; }
        }
    }
    if (slot == nullptr) return false;

    slot->instanceKey = instanceKey;
    slot->param = param;
    copyTextParam(slot->text.data(), slot->text.size(), text);
    it->second->setTextParam(param, slot->text.data());
    return true;
}

const char* ModularSession::textParam(std::uint32_t instanceKey, spec::TextParamId param) const noexcept
{
    const auto* slot = findTextSlot(instanceKey, param);
    return slot != nullptr ? slot->text.data() : "";
}

void ModularSession::applyTextParamsTo(spec::ModuleId module, std::uint32_t instanceKey, IModuleDsp& mod) noexcept
{
    for (const auto& textSpec : spec::kTextParams)
    {
        if (textSpec.module != module) continue;
        if (const auto* slot = findTextSlot(instanceKey, textSpec.id))
            mod.setTextParam(textSpec.id, slot->text.data());
    }
}

} // namespace abd::axmod::dsp
