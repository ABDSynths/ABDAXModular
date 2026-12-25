#include "Modules/Wave34MutableModules.h"
#include "Modules/Wave34Helpers.h"

namespace abd::axmod::dsp {
using namespace wave34_detail;

void MiElementsModule::prepare(double sampleRate, std::uint32_t) noexcept { sampleRate_ = sampleRate > 1000.0 ? static_cast<float>(sampleRate) : 48000.0f; reset(); }
void MiElementsModule::reset() noexcept { voices_.fill(Voice{}); for (std::uint32_t v = 0; v < kMaxPolyVoices; ++v) voices_[v].randomState = 0x9e3779b9u + v; }

void MiElementsModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = clean(value);
    switch (param)
    {
        case spec::ParamId::mi_elements_coarse: coarse_ = std::clamp(v, -24.0f, 24.0f); break;
        case spec::ParamId::mi_elements_geometry: geometry_ = clamp01(v); break;
        case spec::ParamId::mi_elements_brightness: brightness_ = clamp01(v); break;
        case spec::ParamId::mi_elements_damping: damping_ = clamp01(v); break;
        case spec::ParamId::mi_elements_damp: damp_ = clamp01(v); break;
        case spec::ParamId::mi_elements_position: position_ = clamp01(v); break;
        case spec::ParamId::mi_elements_space: space_ = clamp01(v); break;
        case spec::ParamId::mi_elements_exciter: exciter_ = choice(v, 2); break;
        default: break;
    }
}

void MiElementsModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx); const std::uint32_t channels = polyVoiceCount(inputs, 7); setOutputChannels(outputs, 2, channels);
    const float dt = 1.0f / sampleRate_; const float geometry = geometry_; const float brightness = brightness_; const float damping = damping_; const float position = position_; const float space = space_;
    const float stiffness = (geometry - 0.5f) * 1.4f; const float strikeDecay = std::exp(-dt / (0.003f + damp_ * 0.12f)); const float strikeLength = 0.001f + damp_ * 0.01f;
    const float kMode = std::clamp(1.85f - damping * 1.55f - brightness * 0.2f, 0.04f, 1.95f); const float inputScale = 0.025f + brightness * 0.045f;

    for (std::uint32_t voiceIndex = 0; voiceIndex < channels; ++voiceIndex)
    {
        Voice& voice = voices_[voiceIndex];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float vOct = clampSigned(readInput(inputs, 0, voiceIndex, i), 8.0f); const bool gate = readInput(inputs, 1, voiceIndex, i) > 0.5f;
            const float blowIn = clampSigned(readInput(inputs, 2, voiceIndex, i), 4.0f); const float strikeIn = clampSigned(readInput(inputs, 3, voiceIndex, i), 4.0f);
            const float strength = clamp01(readInput(inputs, 4, voiceIndex, i)); const float fm = clampSigned(readInput(inputs, 5, voiceIndex, i), 4.0f); const bool rising = gate && !voice.prevGate; voice.prevGate = gate;
            if (rising) { voice.strike = 1.0f; voice.strikeNoise = randomSigned(voice.randomState); }
            voice.strike *= strikeDecay; const float strikeAgeDecay = voice.strike > 0.001f ? voice.strike : 0.0f;
            const float blowTarget = gate ? 0.25f + 0.75f * brightness + 0.25f * strength : 0.0f; voice.blow += secToCoeff(gate ? 0.004f + damp_ * 0.03f : 0.02f + damp_ * 0.08f, sampleRate_) * (blowTarget - voice.blow); voice.blow = clamp01(voice.blow);
            const float baseFreq = pitchFrequency(vOct + fm * 0.03f, coarse_, sampleRate_); voice.bowPhase += baseFreq * dt; voice.bowPhase -= std::floor(voice.bowPhase);
            const float saw = voice.bowPhase * 2.0f - 1.0f; const float bowFriction = clampSigned((saw + randomSigned(voice.randomState) * 0.15f) * (0.2f + 0.8f * damp_), 4.0f);
            const float blowNoise = randomSigned(voice.randomState); const float strikeNoise = voice.strikeNoise * strikeAgeDecay + randomSigned(voice.randomState) * strikeAgeDecay * 0.2f;
            const float strikeImpulse = voice.strike * voice.strikeNoise * strikeLength * sampleRate_ * 0.02f + strikeAgeDecay * 0.05f;
            float excitation = 0.0f;
            if (exciter_ == 0) excitation += bowFriction * voice.blow; else if (exciter_ == 1) excitation += (blowNoise * voice.blow + blowIn * 0.5f); else excitation += strikeImpulse;
            // The three exciters remain available; this selector chooses dominant character, external ins remain injected.
            excitation = excitation * 0.45f + bowFriction * voice.blow * 0.12f + blowNoise * voice.blow * 0.1f + strikeImpulse * 0.35f + blowIn + strikeIn + strikeNoise * 0.02f;
            excitation *= 0.12f + strength * 0.88f; excitation += fm * 0.05f;

            float centerSum = 0.0f; float sideSum = 0.0f; float harmonic = 1.0f; float stretchFactor = 1.0f; const float ampPosition = position; const float ampShift = geometry * 0.25f;
            for (int m = 0; m < kModes; ++m)
            {
                const float partialFreq = baseFreq * harmonic * stretchFactor; const float partialRatio = harmonic * stretchFactor;
                if (partialFreq < sampleRate_ * 0.49f)
                {
                    const float normalizedFreq = std::clamp(partialFreq / sampleRate_, 0.0001f, 0.48f); const float g = std::tan(kPi * normalizedFreq); const float a1 = 1.0f / (1.0f + g * (g + kMode)); const float a2 = g * a1; const float a3 = g * a2;
                    const float in = excitation * inputScale; Mode& mode = voice.modes[m]; const float v3 = in - mode.ic2; const float v1 = a1 * mode.ic1 + a2 * v3; const float v2 = mode.ic2 + a2 * mode.ic1 + a3 * v3;
                    mode.ic1 = safeOutput(2.0f * v1 - mode.ic1, 32.0f); mode.ic2 = safeOutput(2.0f * v2 - mode.ic2, 32.0f); const float bp = v1;
                    const float scale = (1.0f / std::sqrt(static_cast<float>(m + 1))) * (0.75f + 0.25f * brightness); const float angle = kTwoPi * partialRatio * ampPosition; const float auxAngle = kTwoPi * partialRatio * (ampPosition + ampShift);
                    const float centerAmp = std::cos(angle); const float sideAmp = std::cos(auxAngle); centerSum += bp * centerAmp * scale; sideSum += bp * sideAmp * scale * (1.0f + damping * 0.2f);
                }
                harmonic += 1.0f; if (stiffness < 0.0f) { stretchFactor *= 0.93f; } else { stretchFactor += stiffness * stretchFactor * 0.03f; stretchFactor *= 0.99f; } stretchFactor = std::clamp(stretchFactor, 0.1f, 8.0f);
            }

            const float dryL = safeOutput(centerSum - sideSum, 8.0f); const float dryR = safeOutput(centerSum + sideSum, 8.0f); const float reverbIn = (dryL + dryR) * 0.12f; const int rev = kReverbSize;
            const int r1 = (voice.reverbPos + rev - 509) % rev; const int r2 = (voice.reverbPos + rev - 1321) % rev; const int r3 = (voice.reverbPos + rev - 2741) % rev;
            const float tap1 = voice.reverb[r1]; const float tap2 = voice.reverb[r2]; const float tap3 = voice.reverb[r3]; const float feedback = (tap1 + tap2 - tap3) * 0.33f;
            voice.reverb[voice.reverbPos] = reverbIn + feedback * (0.2f + space * 0.45f); voice.reverb[voice.reverbPos] = safeOutput(voice.reverb[voice.reverbPos], 8.0f); voice.reverbPos = (voice.reverbPos + 1) % rev;
            voice.reverbLp += 0.15f * ((tap1 + tap2 + tap3) * 0.33f - voice.reverbLp); const float wetL = tap1 * 0.45f + voice.reverbLp * 0.35f + tap3 * 0.2f; const float wetR = tap2 * 0.45f + voice.reverbLp * 0.35f + tap1 * 0.2f;
            outputs[0].data[voiceIndex][i] = safeOutput((dryL * (1.0f - space * 0.5f) + wetL * space) * 0.45f); outputs[1].data[voiceIndex][i] = safeOutput((dryR * (1.0f - space * 0.5f) + wetR * space) * 0.45f);
        }
    }
}

void MiFramesModule::prepare(double sampleRate, std::uint32_t) noexcept { sampleRate_ = sampleRate > 1000.0 ? static_cast<float>(sampleRate) : 48000.0f; reset(); }
void MiFramesModule::reset() noexcept { voices_.fill(Voice{}); }

void MiFramesModule::setParam(spec::ParamId param, float value) noexcept
{
    const float v = clean(value);
    switch (param)
    {
        case spec::ParamId::mi_frames_frame: frame_ = clamp01(v); break;
        case spec::ParamId::mi_frames_modulation: modulation_ = clamp01(v); break;
        case spec::ParamId::mi_frames_shift: shift_ = clamp01(v); break;
        case spec::ParamId::mi_frames_ch_1: channels_[0] = clamp01(v); break;
        case spec::ParamId::mi_frames_ch_2: channels_[1] = clamp01(v); break;
        case spec::ParamId::mi_frames_ch_3: channels_[2] = clamp01(v); break;
        case spec::ParamId::mi_frames_ch_4: channels_[3] = clamp01(v); break;
        default: break;
    }
}

void MiFramesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx); const std::uint32_t channels = polyVoiceCount(inputs, 5); setOutputChannels(outputs, 5, channels); const float dt = 1.0f / sampleRate_;
    for (std::uint32_t voiceIndex = 0; voiceIndex < channels; ++voiceIndex)
    {
        Voice& voice = voices_[voiceIndex];
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float frameCv = clampSigned(readInput(inputs, 4, voiceIndex, i), 4.0f); voice.phase += (0.03f + modulation_ * 1.5f) * dt; voice.phase -= std::floor(voice.phase);
            const float lfo = std::sin(kTwoPi * voice.phase); const float pos = clamp01(frame_ + frameCv * 0.25f + modulation_ * 0.35f * lfo + shift_ * 0.25f); const float scaled = pos * (kNumKeyframes - 1); const int a = std::clamp(static_cast<int>(std::floor(scaled)), 0, kNumKeyframes - 1); const int b = std::min(a + 1, kNumKeyframes - 1); const float blend = scaled - static_cast<float>(a);
            float sum = 0.0f;
            for (int ch = 0; ch < kFrameChannels; ++ch)
            {
                const float key = kKeyframeWaypoints[a][ch] + (kKeyframeWaypoints[b][ch] - kKeyframeWaypoints[a][ch]) * blend; const float in = clampSigned(readInput(inputs, static_cast<std::uint16_t>(ch), voiceIndex, i), 4.0f); const float trim = channels_[ch]; const float shiftedKey = kKeyframeWaypoints[(a + 1 + ch) % kNumKeyframes][ch]; const float keyOut = key + shift_ * 0.25f * shiftedKey;
                const float out = trim * (in * keyOut + keyOut * 0.25f); outputs[ch].data[voiceIndex][i] = safeOutput(out, 4.0f); sum += outputs[ch].data[voiceIndex][i];
            }
            outputs[4].data[voiceIndex][i] = safeOutput(sum * 0.25f, 4.0f);
        }
    }
}

} // namespace abd::axmod::dsp
