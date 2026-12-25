#include "Modules/Wave21KsolotiModules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave21Helpers.h"

namespace abd::axmod::dsp {
using namespace wave21ksolotimodules_detail;

void EnvAhdModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void EnvAhdModule::reset() noexcept
{
    value_.fill(0.0f); holdRemaining_.fill(0.0f);
}

void EnvAhdModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::env_ahd_attack: attack_ = std::clamp(value, 0.001f, 10.0f); break;
        case spec::ParamId::env_ahd_hold: hold_ = std::clamp(value, 0.0f, 10.0f); break;
        case spec::ParamId::env_ahd_decay: decay_ = std::clamp(value, 0.001f, 10.0f); break;
        default: break;
    }
}

void EnvAhdModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4); // trig attack hold decay (+ vca in/cv separado)
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        // Los CV de tiempo alargan o acortan cada tramo en cuatro octavas; `hold_cv` suma segundos.
        const float attackTime = std::clamp(attack_ * std::exp2(readInput(inputs, 1, voice, 0) * 4.0f), 0.001f, 20.0f);
        const float decayTime = std::clamp(decay_ * std::exp2(readInput(inputs, 3, voice, 0) * 4.0f), 0.001f, 20.0f);
        const float stepUp = static_cast<float>(1.0 / (static_cast<double>(attackTime) * sampleRate_));
        const float stepDown = static_cast<float>(1.0 / (static_cast<double>(decayTime) * sampleRate_));
        const float dt = static_cast<float>(1.0 / sampleRate_);
        float value = value_[voice]; float holdRemaining = holdRemaining_[voice];

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool gate = isHigh(readInput(inputs, 0, voice, i));
            const float holdCv = readInput(inputs, 2, voice, i); const float holdTime = std::clamp(hold_ + holdCv, 0.0f, 10.0f);

            if (value >= 1.0f)
            {
                if (holdRemaining > 0.0f) { holdRemaining = std::max(0.0f, holdRemaining - dt); outputs[0].data[voice][i] = 1.0f; continue; }
                if (gate) { outputs[0].data[voice][i] = 1.0f; continue; } // hold + gate: max de ambos
                value = std::max(0.0f, value - stepDown); outputs[0].data[voice][i] = PortBus::sanitizeSample(value); continue;
            }

            if (gate)
            {
                value = std::min(1.0f, value + stepUp);
                if (value >= 1.0f) { value = 1.0f; holdRemaining = holdTime; if (holdRemaining > 0.0f) holdRemaining = std::max(0.0f, holdRemaining - dt); }
            }
            else value = std::max(0.0f, value - stepDown);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(value);
        }

        value_[voice] = value; holdRemaining_[voice] = holdRemaining;
    }
}

// --------------------------------------------------------------------- OR gate ---

void GateOrModule::prepare(double, std::uint32_t) noexcept { reset(); }
void GateOrModule::reset() noexcept {}
void GateOrModule::setParam(spec::ParamId, float) noexcept {}

void GateOrModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool open = isHigh(readInput(inputs, 0, voice, i)) || isHigh(readInput(inputs, 1, voice, i));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(open ? 1.0f : 0.0f);
        }
    }
}

// ------------------------------------------------------------------- CV scenes ---

void CvScenesModule::prepare(double, std::uint32_t) noexcept { reset(); }

void CvScenesModule::reset() noexcept
{
    for (std::size_t i = 0; i < scenes_.size(); ++i)
        scenes_[i] = static_cast<float>(i) / static_cast<float>(scenes_.size() - 1);
}

void CvScenesModule::setParam(spec::ParamId param, float value) noexcept
{
    const float clamped = std::clamp(value, 0.0f, 1.0f);
    switch (param)
    {
        case spec::ParamId::cv_scenes_preset_1: scenes_[0] = clamped; break;
        case spec::ParamId::cv_scenes_preset_2: scenes_[1] = clamped; break;
        case spec::ParamId::cv_scenes_preset_3: scenes_[2] = clamped; break;
        case spec::ParamId::cv_scenes_preset_4: scenes_[3] = clamped; break;
        case spec::ParamId::cv_scenes_preset_5: scenes_[4] = clamped; break;
        case spec::ParamId::cv_scenes_preset_6: scenes_[5] = clamped; break;
        case spec::ParamId::cv_scenes_preset_7: scenes_[6] = clamped; break;
        case spec::ParamId::cv_scenes_preset_8: scenes_[7] = clamped; break;
        default: break;
    }
}

void CvScenesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            // SELECT normalizado 0..1 reparte las ocho escenas guardadas.
            const float select = std::clamp(readInput(inputs, 0, voice, i), 0.0f, 1.0f);
            const std::uint32_t index = std::min<std::uint32_t>(7u, static_cast<std::uint32_t>(select * 8.0f));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(scenes_[index]);
        }
    }
}

// --------------------------------------------------------------- Window shaper ---

void WindowShapeModule::prepare(double, std::uint32_t) noexcept { reset(); }
void WindowShapeModule::reset() noexcept {}
void WindowShapeModule::setParam(spec::ParamId, float) noexcept {}

void WindowShapeModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double phase = static_cast<double>(std::clamp(readInput(inputs, 0, voice, i), 0.0f, 1.0f));
            const double window = 0.5 * (1.0 - std::cos(2.0 * kPi * phase));
            outputs[0].data[voice][i] = PortBus::sanitizeSample(static_cast<float>(window));
        }
    }
}

// ------------------------------------------------------------------- PM sine ---

void PmSineModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void PmSineModule::reset() noexcept
{
    phase_.fill(0.0);
    prevSync_.fill(0.0f);
}

void PmSineModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::pm_sine_freq) frequency_ = std::clamp(value, 0.0f, 0.5f);
}

void PmSineModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        double phase = phase_[voice];
        float prevSync = prevSync_[voice];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            // Sync duro: el flanco de subida reinicia el ciclo antes de leer la muestra.
            const float sync = readInput(inputs, 2, voice, i);
            if (sync > 0.0f && prevSync <= 0.0f) phase = 0.0;
            prevSync = sync;

            const double increment = static_cast<double>(frequency_)
                                     + static_cast<double>(readInput(inputs, 0, voice, i));
            // La entrada PM desplaza la fase leida, no la que acumula el oscilador.
            double readout = phase + static_cast<double>(readInput(inputs, 1, voice, i));
            readout -= std::floor(readout);
            outputs[0].data[voice][i] = PortBus::sanitizeSample(
                static_cast<float>(std::sin(2.0 * kPi * readout)));
            phase += increment;
            phase -= std::floor(phase);
        }
        phase_[voice] = phase;
        prevSync_[voice] = prevSync;
    }
}

// ------------------------------------------------------- Note to frequency ---

void NoteToHzModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void NoteToHzModule::reset() noexcept {}
void NoteToHzModule::setParam(spec::ParamId, float) noexcept {}

void NoteToHzModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 1);
    setOutputChannels(outputs, 1, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double note = 60.0 + static_cast<double>(readInput(inputs, 0, voice, i)) * 12.0;
            outputs[0].data[voice][i] = PortBus::sanitizeSample(
                static_cast<float>(hzFromNote(note) / sampleRate_));
        }
    }
}

} // namespace abd::axmod::dsp
