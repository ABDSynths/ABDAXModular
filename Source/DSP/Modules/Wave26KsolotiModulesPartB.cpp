#include "Modules/Wave26KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave26Helpers.h"

namespace abd::axmod::dsp {
using namespace wave26ksolotimodules_detail;

void DualMultiWaveModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void DualMultiWaveModule::reset() noexcept
{
    phase_.fill(0.0);
    prevReset_.fill(false);
}

void DualMultiWaveModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::dual_multi_wave_pitch: pitch_ = std::clamp(value, -24.0f, 24.0f); break;
        case spec::ParamId::dual_multi_wave_pw: pw_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::dual_multi_wave_amp: amp_ = std::clamp(value, -2.0f, 2.0f); break;
        case spec::ParamId::dual_multi_wave_unipolar: unipolar_ = (value >= 0.5f); break;
        case spec::ParamId::dual_multi_wave_wave: wave_ = std::clamp(static_cast<int>(value + 0.5f), 1, 5); break;
        default: break;
    }
}

namespace {
float absf(float x) noexcept { return x < 0.0f ? -x : x; }
}

void DualMultiWaveModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 6);
    setOutputChannels(outputs, 2, channels);

    const double baseInc = 0.0005;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        bool prevReset = prevReset_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float resetIn = readInput(inputs, 5, voice, i);
            if (resetIn > 0.5f && !prevReset) phase = 0.0;
            prevReset = resetIn > 0.5f;

            const float pitchCv = readInput(inputs, 0, voice, i);
            const float phaseCv = readInput(inputs, 1, voice, i);
            const float pwmCv = readInput(inputs, 2, voice, i);
            const float amCv = readInput(inputs, 3, voice, i);
            const int waveSel = std::clamp(wave_ + static_cast<int>(readInput(inputs, 4, voice, i) + 0.5f), 1, 5);

            const double pitch = static_cast<double>(pitch_) + static_cast<double>(pitchCv) * 12.0;
            const double inc = baseInc * std::exp2(pitch * 0.0833333);
            const double phase1 = phase + static_cast<double>(phaseCv);
            const double phase2 = phase1 - 0.25;

            float out0 = 0.0f;
            float out90 = 0.0f;

            const float pw = std::clamp(pw_ + pwmCv, 0.0f, 1.0f);
            switch (waveSel)
            {
                case 1: // triangle
                    out0 = static_cast<float>((1.0 - std::fabs(2.0 * (phase1 - std::floor(phase1)) - 1.0)) * 2.0 - 1.0);
                    out90 = static_cast<float>((1.0 - std::fabs(2.0 * (phase2 - std::floor(phase2)) - 1.0)) * 2.0 - 1.0);
                    break;
                case 2: // sine
                    out0 = static_cast<float>(std::sin(kTwoPi * (phase1 - std::floor(phase1))));
                    out90 = static_cast<float>(std::sin(kTwoPi * (phase2 - std::floor(phase2))));
                    break;
                case 3: // saw rising
                    out0 = static_cast<float>(2.0 * (phase1 - std::floor(phase1)) - 1.0);
                    out90 = static_cast<float>(2.0 * (phase2 - std::floor(phase2)) - 1.0);
                    break;
                case 4: // saw falling
                    out0 = static_cast<float>(1.0 - 2.0 * (phase1 - std::floor(phase1)));
                    out90 = static_cast<float>(1.0 - 2.0 * (phase2 - std::floor(phase2)));
                    break;
                case 5: // square
                    out0 = ((phase1 - std::floor(phase1)) < static_cast<double>(pw)) ? 1.0f : -1.0f;
                    out90 = ((phase2 - std::floor(phase2)) < static_cast<double>(pw)) ? 1.0f : -1.0f;
                    break;
                default:
                    out0 = 0.0f; out90 = 0.0f; break;
            }

            if (!unipolar_)
            {
                // already bipolar for tri/sine/saw; square handled; keep
            }
            else
            {
                out0 = (out0 + 1.0f) * 0.5f;
                out90 = (out90 + 1.0f) * 0.5f;
            }

            const float am = (amp_ + amCv);
            out0 = std::clamp(out0 * am, -2.0f, 2.0f);
            out90 = std::clamp(out90 * am, -2.0f, 2.0f);

            outputs[0].data[voice][i] = PortBus::sanitizeSample(out0);
            outputs[1].data[voice][i] = PortBus::sanitizeSample(out90);

            phase += inc;
            if (phase >= 1.0) phase -= std::floor(phase);
        }

        phase_[voice] = phase;
        prevReset_[voice] = prevReset;
    }
}

// --------------------------------------------------------------- Stereo vol ---

void StereoVolModule::prepare(double, std::uint32_t) noexcept { reset(); }
void StereoVolModule::reset() noexcept {}
void StereoVolModule::setParam(spec::ParamId, float) noexcept {}

void StereoVolModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 2, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vol = readInput(inputs, 2, voice, i);
            const float v = (vol == 0.0f) ? 1.0f : vol;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, 0, voice, i) * v);
            outputs[1].data[voice][i] = PortBus::sanitizeSample(readInput(inputs, 1, voice, i) * v);
        }
    }
}

} // namespace abd::axmod::dsp
