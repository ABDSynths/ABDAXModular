#include "Modules/Wave33MutableModules.h"
#include "Modules/Wave33Helpers.h"

namespace abd::axmod::dsp {
using namespace wave33_detail;

void MiStagesModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void MiStagesModule::reset() noexcept
{
    voices_.fill(Voice{});
}

void MiStagesModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = clean(value);
    switch (param)
    {
        case spec::ParamId::mi_stages_segments: segments_ = std::clamp(choice(v, kSegments - 1) + 1, 1, kSegments); break;
        case spec::ParamId::mi_stages_mode: mode_ = choice(v, 2); break;
        case spec::ParamId::mi_stages_shape: shape_ = std::clamp(v, 0.0f, 127.0f); break;
        case spec::ParamId::mi_stages_level: level_ = std::clamp(v, 0.0f, 127.0f); break;
        case spec::ParamId::mi_stages_time: time_ = std::clamp(v, 0.0f, 127.0f); break;
        case spec::ParamId::mi_stages_type_1: types_[0] = choice(v, kStageTypes - 1); break;
        case spec::ParamId::mi_stages_type_2: types_[1] = choice(v, kStageTypes - 1); break;
        case spec::ParamId::mi_stages_type_3: types_[2] = choice(v, kStageTypes - 1); break;
        case spec::ParamId::mi_stages_type_4: types_[3] = choice(v, kStageTypes - 1); break;
        case spec::ParamId::mi_stages_type_5: types_[4] = choice(v, kStageTypes - 1); break;
        case spec::ParamId::mi_stages_type_6: types_[5] = choice(v, kStageTypes - 1); break;
        default: break;
    }
}

float MiStagesModule::curve(float phase) const noexcept
{
    const float p = clamp01(phase);
    const float shape = norm127(shape_);
    const float exponent = std::exp2((shape - 0.5f) * 4.0f);
    return std::pow(p, exponent);
}

void MiStagesModule::beginSegment(Voice& voice, float generated) noexcept
{
    const int type = types_[std::clamp(voice.segment, 0, kSegments - 1)];
    voice.start = voice.value;
    voice.target = type == 1 ? generated : (type == 2 ? voice.start : generated);
    voice.phase = 0.0f;
    if (type == 1) voice.value = voice.target;
}

void MiStagesModule::finishSegment(Voice& voice, float) noexcept
{
    const int type = types_[std::clamp(voice.segment, 0, kSegments - 1)];
    voice.value = type == 2 ? voice.start : voice.target;
    voice.segment += 1;
    if (voice.segment >= activeSegments())
    {
        if (mode_ == 2)
        {
            voice.segment = 0;
            beginSegment(voice, generatedTarget(0));
        }
        else
        {
            voice.running = false;
        }
    }
    else
    {
        beginSegment(voice, generatedTarget(voice.segment));
    }
}

void MiStagesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, kSegments, channels);
    const float sampleRate = static_cast<float>(sampleRate_);
    const int segments = activeSegments();
    const float totalSeconds = 0.02f + norm127(time_) * 3.0f;
    const float segmentSamples = std::max(1.0f, sampleRate * totalSeconds / static_cast<float>(segments));
    const float outputLevel = norm127(level_) * 1.5f;

    for (std::uint32_t voiceIndex = 0; voiceIndex < channels; ++voiceIndex)
    {
        Voice& voice = voices_[voiceIndex];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const bool gate = readInput(inputs, 0, voiceIndex, i) > 0.5f;
            const bool trig = readInput(inputs, 1, voiceIndex, i) > 0.5f;
            const bool gateRise = gate && voice.prevGate <= 0.5f;
            const bool trigRise = trig && voice.prevTrig <= 0.5f;
            voice.prevGate = readInput(inputs, 0, voiceIndex, i);
            voice.prevTrig = readInput(inputs, 1, voiceIndex, i);

            const bool restart = mode_ == 0 ? gateRise : (trigRise || gateRise);
            if (restart || (mode_ == 2 && !voice.running))
            {
                voice.segment = 0;
                beginSegment(voice, generatedTarget(0));
                voice.running = true;
            }
            if (mode_ == 0 && !gate)
            {
                voice.running = false;
                voice.phase = 0.0f;
            }

            if (voice.running)
            {
                const int type = types_[std::clamp(voice.segment, 0, kSegments - 1)];
                if (type == 1)
                {
                    voice.value = voice.target;
                }
                else if (type == 2)
                {
                    voice.value = voice.start;
                }
                else
                {
                    voice.value = voice.start + (voice.target - voice.start) * curve(voice.phase);
                }
                voice.phase += 1.0f;
                if (voice.phase >= segmentSamples) finishSegment(voice, 0.0f);
            }

            const float cv = clampSigned(readInput(inputs, 2, voiceIndex, i), 4.0f);
            const float levelIn = readInput(inputs, 3, voiceIndex, i);
            const float levelScale = std::clamp(outputLevel + clamp01(levelIn), 0.0f, 3.0f);
            const float shapedValue = clampSigned(voice.value + cv * 0.25f);
            for (int out = 0; out < kSegments; ++out)
            {
                const bool active = voice.running && voice.segment == out;
                outputs[out].data[voiceIndex][i] = safeOutput(active ? shapedValue * levelScale : 0.0f);
            }
        }
    }
}

} // namespace abd::axmod::dsp
