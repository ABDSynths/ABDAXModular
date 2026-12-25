#include "Modules/Wave27MutableModules.h"
#include "Modules/Wave27MutableHelpers.h"

namespace abd::axmod::dsp {
using namespace wave27m_detail;

void BrdsStruckBellModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void BrdsStruckBellModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void BrdsStruckBellModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::brds_struckbell_pitch: semitones_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::brds_struckbell_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::brds_struckbell_color: color_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void BrdsStruckBellModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 1, channels);

    // Inharmonic partial ratios and amplitudes measured from Braids' StruckBell.
    static constexpr double kPartialSemitones[kPartials] = {
        -10.03, -10.02, -1.44, -1.43, 3.01, 9.18, 12.0, 17.45, 19.02, 22.92, 24.30 };
    static constexpr float kPartialAmplitudes[kPartials] = {
        0.25f, 0.1675f, 0.25f, 0.45f, 0.667f, 0.4175f, 0.365f, 0.3325f, 0.3325f, 0.1875f, 0.3325f };
    static constexpr std::uint16_t kDecayLong[kPartials] = {
        65533, 65533, 65533, 65532, 65531, 65531, 65530, 65529, 65527, 65523, 65519 };
    static constexpr std::uint16_t kDecayShort[kPartials] = {
        65308, 65283, 65186, 65123, 64839, 64889, 64632, 64409, 64038, 63302, 62575 };

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const float timbre = std::clamp((timbre_ + readInput(inputs, 1, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float color = std::clamp((color_ + readInput(inputs, 2, voice, 0) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
        const float pitchCv = readInput(inputs, 0, voice, 0);
        const double note = 60.0 + static_cast<double>(semitones_) + static_cast<double>(pitchCv) * 12.0;
        // Braids: color adds up to two semitones, sharp on odd partials, flat on even.
        const double detune = static_cast<double>(color) * 2.0;

        for (std::uint32_t p = 0; p < kPartials; ++p)
        {
            const double offset = kPartialSemitones[p] + ((p & 1u) ? detune : -detune);
            // Braids doubles the partial increments: the bell sits one octave up.
            st.increment[p] = 2.0 * hzFromNote(note + offset) / sampleRate_;
        }

        // Braids: timbre blends each partial between its short and long decay;
        // at the top the bell drones with no energy loss.
        std::array<float, kPartials> decay{};
        if (timbre * 32767.0f >= 32000.0f)
        {
            decay.fill(1.0f);
        }
        else
        {
            const float balanceUnits = static_cast<float>(
                static_cast<int>(32767.0f - timbre * 32767.0f) >> 8);
            const float balance = (balanceUnits * balanceUnits) / 128.0f;
            for (std::uint32_t p = 0; p < kPartials; ++p)
            {
                const float lng = static_cast<float>(kDecayLong[p]);
                const float shr = static_cast<float>(kDecayShort[p]);
                decay[p] = (lng - (lng - shr) * balance / 128.0f) / 65536.0f;
            }
        }

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float strike = readInput(inputs, 3, voice, i);
            if (strike > 0.5f && st.prevStrike <= 0.5f)
            {
                for (std::uint32_t p = 0; p < kPartials; ++p)
                {
                    st.amp[p] = kPartialAmplitudes[p];
                    st.phase[p] = 0.25;
                }
            }
            st.prevStrike = strike;

            float sum = 0.0f;
            for (std::uint32_t p = 0; p < kPartials; ++p)
            {
                sum += st.amp[p] * static_cast<float>(std::sin(kTwoPi * st.phase[p]));
                st.phase[p] += st.increment[p];
                if (st.phase[p] >= 1.0) st.phase[p] -= std::floor(st.phase[p]);
                st.amp[p] *= decay[p];
            }

            outputs[0].data[voice][i] = PortBus::sanitizeSample(sum * 0.22f);
        }
    }
}

// -------------------------------------------------------------- rngs_reverb ---

void RngsReverbModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    static constexpr std::uint32_t kSizes[kNumLines] = {
        150, 214, 319, 527, 2182, 2690, 4501, 2525, 2197, 6312 };
    for (std::uint32_t i = 0; i < kNumLines; ++i) lines_[i].size = kSizes[i];
    reset();
}

void RngsReverbModule::reset() noexcept
{
    for (auto& line : lines_)
    {
        line.buffer.fill(0.0f);
        line.pos = 0;
    }
    lp1_ = 0.0f;
    lp2_ = 0.0f;
}

void RngsReverbModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::rngs_reverb_amount: amount_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::rngs_reverb_time: time_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::rngs_reverb_diffusion: diffusion_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::rngs_reverb_gain: gain_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::rngs_reverb_lowpass: lowpass_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

float RngsReverbModule::allpass(DelayLine& line, float input, float gain) noexcept
{
    // Rings' WriteAllPass: the delay stores x - g*read, the output is x*g + read*(1 - g^2).
    const float delayed = line.buffer[line.pos];
    const float output = gain * input + (1.0f - gain * gain) * delayed;
    line.buffer[line.pos] = input - gain * delayed;
    if (++line.pos >= line.size) line.pos = 0;
    return output;
}

float RngsReverbModule::readDelay(const DelayLine& line, std::uint32_t samples) const noexcept
{
    const std::uint32_t size = std::max(line.size, 1u);
    const std::uint32_t offset = samples % size;
    const std::uint32_t index = (line.pos + size - offset) % size;
    return line.buffer[index];
}

void RngsReverbModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;

    const float kap = 0.25f + diffusion_ * 0.5f;
    const float feedback = 0.2f + time_ * 0.75f;
    const float lpCoefficient = 0.05f + lowpass_ * 0.9f;
    const float inputGain = 0.05f + gain_ * 0.65f;

    const auto writeDelay = [](DelayLine& line, float value) {
        line.buffer[line.pos] = value;
        if (++line.pos >= line.size) line.pos = 0;
    };

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float inL = readInput(inputs, 0, 0, i);
        const float inR = readInput(inputs, 1, 0, i);
        const float input = (inL + inR) * 0.5f * inputGain;

        float diffused = input;
        diffused = allpass(lines_[0], diffused, -kap);
        diffused = allpass(lines_[1], diffused, -kap);
        diffused = allpass(lines_[2], diffused, -kap);
        diffused = allpass(lines_[3], diffused, -kap);

        const float tailRight = readDelay(lines_[9], 6261) * feedback;
        lp1_ = clampState(lp1_ + lpCoefficient * ((diffused + tailRight) - lp1_));
        float loopL = allpass(lines_[4], lp1_, kap);
        loopL = allpass(lines_[5], loopL, -kap);
        writeDelay(lines_[6], loopL);
        const float wetL = loopL * 2.0f;

        const float tailLeft = readDelay(lines_[6], 4460) * feedback;
        lp2_ = clampState(lp2_ + lpCoefficient * ((diffused + tailLeft) - lp2_));
        float loopR = allpass(lines_[7], lp2_, -kap);
        loopR = allpass(lines_[8], loopR, kap);
        writeDelay(lines_[9], loopR);
        const float wetR = loopR * 2.0f;

        outputs[0].data[0][i] = PortBus::sanitizeSample(std::clamp(inL + (wetL - inL) * amount_, -4.0f, 4.0f));
        outputs[1].data[0][i] = PortBus::sanitizeSample(std::clamp(inR + (wetR - inR) * amount_, -4.0f, 4.0f));
    }
}

} // namespace abd::axmod::dsp
