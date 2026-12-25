#include "Modules/Wave27MutableModules.h"
#include "Modules/Wave27MutableHelpers.h"

namespace abd::axmod::dsp {
using namespace wave27m_detail;

// ------------------------------------------------------------ brds_sawswarm ---

void BrdsSawswarmModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsSawswarmModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsSawswarmModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_sawswarm_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_sawswarm_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_sawswarm_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsSawswarmModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 5);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const float timbre = std::clamp((timbre_ + readInput(inputs, 1, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float color = std::clamp((color_ + readInput(inputs, 2, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);

        // Braids: detune = ((timbre * 32767 + 1024) ^ 2) >> 9, spread over seven saws.
        const double timbreParam = static_cast<double>(timbre) * 32767.0;
        const double detuneStep = (timbreParam + 1024.0) * (timbreParam + 1024.0)
            / (512.0 * 65536.0 * 128.0);
        // Braids: the SVF cutoff sits +-64 semitones around the note (knee at 1/3).
        const double colorParam = static_cast<double>(color) * 32767.0;
        const double colorOffset = ((colorParam < 10922.0)
            ? (colorParam - 10922.0) * 0.75
            : (colorParam - 10922.0) * 0.375) / 128.0;

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitchCv = readInput(inputs, 0, voice, i);
            const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
            const double increment = hzFromNote(note) / sampleRate_;

            const float sync = readInput(inputs, 3, voice, i);
            if (sync > 0.0f && st.prevSync <= 0.0f) st.phase.fill(0.0);
            st.prevSync = sync;

            const float strike = readInput(inputs, 4, voice, i);
            if (strike > 0.5f && st.prevStrike <= 0.5f)
            {
                for (std::uint32_t p = 0; p < kPartials; ++p)
                    st.phase[p] = static_cast<double>(noiseFrom(st.rng)) * 0.5 + 0.5;
            }
            st.prevStrike = strike;

            float sum = 0.0f;
            for (std::uint32_t p = 0; p < kPartials; ++p)
            {
                const double semitones = detuneStep * (static_cast<double>(p) - 3.0);
                const double partialIncrement = increment * std::exp2(semitones / 12.0);
                double phase = st.phase[p] + partialIncrement;
                if (phase >= 1.0) phase -= std::floor(phase);
                st.phase[p] = phase;
                sum += static_cast<float>(2.0 * phase - 1.0);
            }
            sum *= 0.875f / static_cast<float>(kPartials);

            // Moderate overdrive and resonant SVF high-pass, both from Braids.
            const float driven = std::tanh(2.0f * sum) * 1.0372f;
            const double cutoffHz = std::clamp(hzFromNote(note + colorOffset), 20.0, 6000.0);
            const float f = static_cast<float>(std::min(2.0 * std::sin(kPi * cutoffHz / sampleRate_), 0.765));
            const float notch = driven - 1.99f * st.band;
            st.low = clampState(st.low + f * st.band);
            const float high = notch - st.low;
            st.band = clampState(st.band + f * high);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(high * 0.9f);
        }
    }
}

// --------------------------------------------------------------- brds_vosim ---

void BrdsVosimModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsVosimModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsVosimModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_vosim_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_vosim_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_vosim_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsVosimModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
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
        // Braids: formant frequency is absolute (parameter / 2 in 1/128 semitones).
        const double formantIncrement[2] = {
            std::clamp(hzFromNote(static_cast<double>(timbre) * 128.0), 20.0, sampleRate_ * 0.45) / sampleRate_,
            std::clamp(hzFromNote(static_cast<double>(color) * 128.0), 20.0, sampleRate_ * 0.45) / sampleRate_ };

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitchCv = readInput(inputs, 0, voice, i);
            const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
            const double increment = hzFromNote(note) / sampleRate_;

            const float sync = readInput(inputs, 3, voice, i);
            if (sync > 0.0f && st.prevSync <= 0.0f)
            {
                st.phase = 0.0;
                st.formant[0] = 0.0;
                st.formant[1] = 0.0;
            }
            st.prevSync = sync;

            st.phase += increment;
            const bool wrapped = st.phase >= 1.0;
            if (wrapped) st.phase -= std::floor(st.phase);

            float sample = 0.0f;
            if (!wrapped)
            {
                // Braids' lut_bell: fast half-Hann attack (1/16) then a long fall.
                const double u = st.phase;
                const double window = (u < 0.0625)
                    ? 0.5 * (1.0 - std::cos(kTwoPi * (u * 16.0) / 31.0))
                    : 0.5 * (1.0 + std::cos(kPi * (u - 0.0625) / 0.9375));
                float formants = 0.0f;
                for (std::uint32_t f = 0; f < 2; ++f)
                {
                    st.formant[f] += formantIncrement[f];
                    if (st.formant[f] >= 1.0) st.formant[f] -= std::floor(st.formant[f]);
                    const float gain = (f == 0) ? 0.5f : 0.25f;
                    formants += gain * static_cast<float>(std::sin(kTwoPi * st.formant[f]));
                }
                sample = formants * static_cast<float>(window);
            }
            else
            {
                st.formant[0] = 0.0;
                st.formant[1] = 0.0;
            }

            outputs[0].data[voice][i] = PortBus::sanitizeSample(sample * 1.2f);
        }
    }
}

// ------------------------------------------------------------------ brds_fm ---

void BrdsFmModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsFmModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsFmModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_fm_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_fm_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_fm_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsFmModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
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
        // Braids: modulator = (12 st + (color - 1/2) * 128 st) / 2, index up to 2*pi.
        const double ratio = std::exp2((12.0 + (static_cast<double>(color) - 0.5) * 128.0) / 12.0) * 0.5;
        const float index = timbre * static_cast<float>(kTwoPi);

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitchCv = readInput(inputs, 0, voice, i);
            const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
            const double carrierIncrement = hzFromNote(note) / sampleRate_;

            const float modulator = static_cast<float>(std::sin(kTwoPi * st.modulator));
            const float sample = static_cast<float>(std::sin(kTwoPi * st.carrier + static_cast<double>(index) * modulator));

            st.carrier += carrierIncrement;
            if (st.carrier >= 1.0) st.carrier -= std::floor(st.carrier);
            st.modulator += carrierIncrement * ratio;
            if (st.modulator >= 1.0) st.modulator -= std::floor(st.modulator);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(sample * 0.9f);
        }
    }
}

// ----------------------------------------------------------- brds_feedbackfm ---

} // namespace abd::axmod::dsp
