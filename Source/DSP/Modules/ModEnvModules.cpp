#include "Modules/Wave1Modules.h"
#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

void MidiCvModule::prepare(double, std::uint32_t) noexcept
{
    reset();
}

void MidiCvModule::reset() noexcept
{
    gateHigh_ = false;
    pendingTrigger_ = false;
    voiceAge_ = 0;
    for (Voice& voice : voices_)
        voice = Voice{};
}

void MidiCvModule::setVoiceCount(int voices) noexcept
{
    const int next = std::clamp(voices, 1, static_cast<int>(kMaxPolyVoices));
    if (next == voiceCount_) return;

    const bool wasMono = (voiceCount_ == 1);
    voiceCount_ = next;

    if (voiceCount_ == 1)
    {
        int newest = -1;
        std::uint32_t newestAge = 0;
        for (int i = 0; i < static_cast<int>(kMaxPolyVoices); ++i)
        {
            const Voice& voice = voices_[static_cast<std::size_t>(i)];
            if (voice.gate && (newest < 0 || voice.age >= newestAge))
            {
                newest = i;
                newestAge = voice.age;
            }
        }
        if (newest >= 0)
        {
            lastNote_ = voices_[static_cast<std::size_t>(newest)].note;
            velocity_ = voices_[static_cast<std::size_t>(newest)].velocity;
            gateHigh_ = true;
            pendingTrigger_ = true;
        }
        else
        {
            gateHigh_ = false;
            pendingTrigger_ = false;
        }
        for (Voice& voice : voices_)
            voice = Voice{};
    }
    else
    {
        for (int i = voiceCount_; i < static_cast<int>(kMaxPolyVoices); ++i)
            voices_[static_cast<std::size_t>(i)] = Voice{};

        if (wasMono && gateHigh_)
        {
            Voice& voice = voices_[0];
            voice.note = lastNote_;
            voice.velocity = velocity_;
            voice.gate = true;
            voice.trigger = true;
            voice.age = ++voiceAge_;
        }
    }
}

int MidiCvModule::findVoiceForNote(int midiNote) const noexcept
{
    for (int i = 0; i < voiceCount_; ++i)
    {
        const Voice& voice = voices_[static_cast<std::size_t>(i)];
        if (voice.gate && voice.note == midiNote) return i;
    }
    return -1;
}

int MidiCvModule::findFreeVoice() const noexcept
{
    for (int i = 0; i < voiceCount_; ++i)
    {
        if (!voices_[static_cast<std::size_t>(i)].gate) return i;
    }
    return -1;
}

int MidiCvModule::findOldestVoice() const noexcept
{
    int oldest = 0;
    std::uint32_t oldestAge = voices_[0].age;
    for (int i = 1; i < voiceCount_; ++i)
    {
        if (voices_[static_cast<std::size_t>(i)].age < oldestAge)
        {
            oldest = i;
            oldestAge = voices_[static_cast<std::size_t>(i)].age;
        }
    }
    return oldest;
}

void MidiCvModule::noteOnPolyphonic(int midiNote, float velocity01) noexcept
{
    int voiceIndex = findVoiceForNote(midiNote);
    if (voiceIndex < 0) voiceIndex = findFreeVoice();
    if (voiceIndex < 0) voiceIndex = findOldestVoice();

    Voice& voice = voices_[static_cast<std::size_t>(voiceIndex)];
    voice.note = midiNote;
    voice.velocity = velocity01;
    voice.gate = true;
    voice.trigger = true;
    voice.age = ++voiceAge_;
}

void MidiCvModule::noteOffPolyphonic(int midiNote) noexcept
{
    for (int i = 0; i < voiceCount_; ++i)
    {
        Voice& voice = voices_[static_cast<std::size_t>(i)];
        if (voice.gate && voice.note == midiNote)
            voice = Voice{};
    }
    if (midiNote == lastNote_)
        gateHigh_ = false;
}

int MidiCvModule::activeVoiceCount() const noexcept
{
    if (voiceCount_ == 1) return gateHigh_ ? 1 : 0;
    int active = 0;
    for (int i = 0; i < voiceCount_; ++i)
        if (voices_[static_cast<std::size_t>(i)].gate) ++active;
    return active;
}

void MidiCvModule::noteOn(int midiNote, float velocity01) noexcept
{
    lastNote_ = std::clamp(midiNote, 0, 127);
    velocity_ = std::clamp(velocity01, 0.0f, 1.0f);
    gateHigh_ = true;
    pendingTrigger_ = true;
    if (voiceCount_ > 1)
        noteOnPolyphonic(lastNote_, velocity_);
}

void MidiCvModule::noteOff(int midiNote) noexcept
{
    if (voiceCount_ > 1)
    {
        noteOffPolyphonic(std::clamp(midiNote, 0, 127));
        return;
    }
    if (midiNote == lastNote_)
    {
        gateHigh_ = false;
    }
}

void MidiCvModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::midi_cv_bend_range)
    {
        bendRangeSemitones_ = std::clamp(value, 1.0f, 24.0f);
    }
    else if (param == spec::ParamId::midi_cv_voices)
    {
        setVoiceCount(static_cast<int>(std::lround(value)));
    }
}

void MidiCvModule::process(const ProcessContext& ctx, const PortBus*, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));

    if (voiceCount_ <= 1)
    {
        const float vOct = static_cast<float>(lastNote_ - 60) / 12.0f + (pitchBend_ * bendRangeSemitones_) / 12.0f;
        const float gate = gateHigh_ ? 1.0f : 0.0f;

        for (int p = 0; p < 5; ++p) outputs[p].activeChannels = 1;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            outputs[0].data[0][i] = vOct;
            outputs[1].data[0][i] = gate;
            outputs[2].data[0][i] = (i == 0 && pendingTrigger_) ? 1.0f : 0.0f;
            outputs[3].data[0][i] = velocity_;
            outputs[4].data[0][i] = modWheel_;
        }
        pendingTrigger_ = false;
        return;
    }

    const std::uint32_t channels = static_cast<std::uint32_t>(voiceCount_);
    for (int p = 0; p < 5; ++p) outputs[p].activeChannels = channels;

    for (std::uint32_t channel = 0; channel < channels; ++channel)
    {
        Voice& voice = voices_[static_cast<std::size_t>(channel)];
        const float vOct = voice.gate
            ? static_cast<float>(voice.note - 60) / 12.0f + (pitchBend_ * bendRangeSemitones_) / 12.0f
            : 0.0f;
        const float gate = voice.gate ? 1.0f : 0.0f;
        const float trigger = voice.trigger ? 1.0f : 0.0f;
        const float velocity = voice.gate ? voice.velocity : 0.0f;

        for (std::uint32_t i = 0; i < n; ++i)
        {
            outputs[0].data[channel][i] = vOct;
            outputs[1].data[channel][i] = gate;
            outputs[2].data[channel][i] = (i == 0) ? trigger : 0.0f;
            outputs[3].data[channel][i] = velocity;
            outputs[4].data[channel][i] = modWheel_;
        }
        voice.trigger = false;
    }
}

} // namespace abd::axmod::dsp
