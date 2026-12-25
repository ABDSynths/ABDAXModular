#include "Modules/Wave27MutableModules.h"
#include "Modules/Wave27MutableHelpers.h"

namespace abd::axmod::dsp {
using namespace wave27m_detail;

void BrdsFeedbackFmModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsFeedbackFmModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsFeedbackFmModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_feedbackfm_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_feedbackfm_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_feedbackfm_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsFeedbackFmModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const float timbre = std::clamp((timbre_ + readInput(inputs, 1, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float color = std::clamp((color_ + readInput(inputs, 2, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        // Braids: modulator = (12 st + (color - 1/2) * 128 st) / 2.
        const double ratio = std::exp2((12.0 + (static_cast<double>(color) - 0.5) * 128.0) / 12.0) * 0.5;

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitchCv = readInput(inputs, 0, voice, i);
            const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
            const double carrierIncrement = hzFromNote(note) / sampleRate_;

            // Braids: the index shrinks as the note goes up so the feedback
            // stays stable; color shifts that knee up or down.
            const double attenRaw = note * 128.0 - 9216.0
                + (static_cast<double>(color) * 32767.0 - 16384.0) * 0.5;
            const float attenuation = static_cast<float>(
                std::clamp(32767.0 - 4.0 * attenRaw, 0.0, 32767.0) / 32768.0);

            // Braids: the previous sample shifts the modulator by up to 1/8 cycle.
            const double modulator = std::sin(kTwoPi * (st.modulator + static_cast<double>(st.previous) * 0.125));
            // Braids packs this as (sine * index * attenuation) << 1 over 2^32,
            // i.e. at most half a cycle of offset.
            const double pm = 0.5 * modulator * static_cast<double>(timbre * attenuation);
            const float sample = static_cast<float>(std::sin(kTwoPi * (st.carrier + pm)));
            st.previous = sample;

            st.carrier += carrierIncrement;
            if (st.carrier >= 1.0) st.carrier -= std::floor(st.carrier);
            st.modulator += carrierIncrement * ratio;
            if (st.modulator >= 1.0) st.modulator -= std::floor(st.modulator);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(sample * 0.9f);
        }
    }
}

// -------------------------------------------------------------- brds_plucked ---

void BrdsPluckedModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsPluckedModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsPluckedModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_plucked_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_plucked_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_plucked_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsPluckedModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const float timbre = std::clamp((timbre_ + readInput(inputs, 1, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float color = std::clamp((color_ + readInput(inputs, 2, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float timbreParam = timbre * 32767.0f;
        // Braids: above the middle the line updates rarely (bright, ringing);
        // below it every write is averaged and the loss grows with the detune.
        const std::uint32_t updateProbability = (timbreParam < 16384.0f)
            ? 65535u
            : static_cast<std::uint32_t>(131072.0f - std::floor(timbreParam / 8.0f) * 31.0f);

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitchCv = readInput(inputs, 0, voice, i);
            const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
            // Braids doubles the increment at the top of RenderPlucked: the
            // string sounds one octave above the note.
            const double hz = std::clamp(2.0 * hzFromNote(note),
                                         sampleRate_ / static_cast<double>(kLineSize), 12000.0);
            const double delaySamples = sampleRate_ / hz;

            const float strike = readInput(inputs, 3, voice, i);
            if (strike > 0.5f && st.prevStrike <= 0.5f)
            {
                st.activeString = (st.activeString + 1u) % kStrings;
                StringState& s = st.strings[st.activeString];
                // Braids: keep at least 512 samples per period at 96 kHz, which
                // halves the line and doubles the oversampling for short strings.
                s.shift = 0;
                double period96 = 96000.0 / hz;
                while (period96 * static_cast<double>(1u << s.shift) < 512.0) ++s.shift;
                s.size = kLineSize >> s.shift;
                s.mask = s.size - 1u;
                s.write = 0;
                // Deliberate deviation: Braids keeps whatever was below the
                // excitation pointer, so its attack inherits the previous note.
                // Clearing makes every pluck start from a known state.
                s.line.fill(0.0f);
                // Braids only indexes phase modulo the line, so re-align the
                // cursor when the oversampling shift changes the line length.
                s.pos = std::fmod(s.pos, static_cast<double>(s.size));
                const double width = 1.5 * static_cast<double>(color) * 32767.0;
                s.initRemaining = static_cast<std::uint32_t>(
                    static_cast<double>(s.size) * (8192.0 + width) / 65536.0);
                if (s.initRemaining == 0u) s.initRemaining = 1u;
                s.delaySamples = delaySamples;
                s.minDelaySamples = delaySamples * 0.5;  // at most one octave up
                s.active = true;
            }
            st.prevStrike = strike;

            // Braids: loss = (4096 - period_96k>>14) scaled by the low half of
            // the timbre; the high half sustains with no loss at all.
            float loss = 4096.0f - static_cast<float>(hz * 2.7306667);
            loss = std::max(loss, 256.0f);
            loss = (timbreParam < 16384.0f)
                ? loss * (16384.0f - timbreParam) / 16384.0f
                : 0.0f;
            const float gain = 1.0f - loss / 32768.0f;

            float sample = 0.0f;
            for (std::uint32_t k = 0; k < kStrings; ++k)
            {
                StringState& s = st.strings[k];
                if (!s.active) continue;
                // Braids only retunes the string that was struck last; older
                // strings keep the pitch they had, so overlapping plucks hold.
                if (k == st.activeString)
                    s.delaySamples = std::max(delaySamples, s.minDelaySamples);

                if (s.initRemaining > 0u)
                {
                    --s.initRemaining;
                    const std::uint32_t index = s.initRemaining;
                    const float excitation = 0.25f * (s.line[index] + 3.0f * noiseFrom(s.rng));
                    s.line[index] = excitation;
                    sample += excitation;
                    continue;
                }

                s.pos += static_cast<double>(s.size) / s.delaySamples;
                while (s.pos >= static_cast<double>(s.size)) s.pos -= static_cast<double>(s.size);
                const std::uint32_t readPtr = (static_cast<std::uint32_t>(s.pos) + 2u) & s.mask;

                std::uint32_t w = s.write;
                while (w != readPtr)
                {
                    const std::uint32_t next = (w + 1u) & s.mask;
                    if ((nextWord(s.rng) & 0xffffu) <= updateProbability)
                    {
                        const float averaged = 0.5f * (s.line[w] + s.line[next]);
                        s.line[w] = (loss > 0.0f) ? averaged * gain : averaged;
                    }
                    w = next;
                }
                s.write = w;

                const double base = std::floor(s.pos);
                const std::uint32_t i0 = static_cast<std::uint32_t>(base) & s.mask;
                const std::uint32_t i1 = (i0 + 1u) & s.mask;
                const float frac = static_cast<float>(s.pos - base);
                sample += s.line[i0] + (s.line[i1] - s.line[i0]) * frac;
            }

            outputs[0].data[voice][i] = PortBus::sanitizeSample(std::clamp(sample, -1.0f, 1.0f));
        }
    }
}

// ----------------------------------------------------------- brds_struckbell ---

} // namespace abd::axmod::dsp
