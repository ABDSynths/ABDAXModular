#include "Modules/Wave1Modules.h"
#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

void LfoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? static_cast<float>(sampleRate) : 48000.0f;
    lfo_.prepare(sampleRate);
    lfo_.setKeySyncMode(0);
    reset();
}

void LfoModule::reset() noexcept
{
    lfo_.reset(0.0f);
    pwPhase_ = 0.0f;
    prevReset_ = 0.0f;
}

void LfoModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::lfo_waveform:
        {
            const int w = std::clamp(static_cast<int>(std::lround(value)), 0, 4);
            waveform_ = w;
            if (w == 0)
                lfo_.setWaveformLFO2(abd::synth::LFOWaveformLFO2::Sine);
            else if (w == 1)
                lfo_.setWaveformLFO1(abd::synth::LFOWaveform::Triangle);
            else if (w == 2)
                lfo_.setWaveformLFO1(abd::synth::LFOWaveform::Sawtooth);
            else if (w == 3)
                lfo_.setWaveformLFO1(abd::synth::LFOWaveform::Square);
            else
                lfo_.setWaveformLFO1(abd::synth::LFOWaveform::SampleAndHold);
            break;
        }
        case spec::ParamId::lfo_rate:
            rateHz_ = std::clamp(value, 0.02f, 40.0f);
            lfo_.setFrequencyHz(rateHz_);
            break;
        case spec::ParamId::lfo_bipolar: bipolar_ = (value >= 0.5f); break;
        case spec::ParamId::lfo_phase: pwPhase_ = std::clamp(value, 0.0f, 1.0f); lfo_.reset(std::clamp(value, 0.0f, 1.0f)); break;
        case spec::ParamId::lfo_pw: pw_ = std::clamp(value, 0.05f, 0.95f); break;
        default: break;
    }
}

void LfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float rateCv = inputs ? PortBus::sanitizeSample(inputs[0].data[0][i]) : 0.0f;
        const float resetSig = inputs ? PortBus::sanitizeSample(inputs[1].data[0][i]) : 0.0f;
        const bool resetRising = resetSig > 0.5f && prevReset_ <= 0.5f;
        if (resetRising) { lfo_.resetPhase(); pwPhase_ = 0.0f; }
        prevReset_ = resetSig;
        float val = 0.0f;
        if (waveform_ == 3) // cuadrada con ancho de pulso; no requiere memoria dinamica
        {
            const float pwCv = inputs ? PortBus::sanitizeSample(inputs[2].data[0][i]) : 0.0f;
            const float pulseWidth = std::clamp(pw_ + pwCv * 0.5f, 0.02f, 0.98f);
            float phaseStep = rateHz_ / sampleRate_;
            if (std::abs(rateCv) > 0.0001f)
            {
                float modFreq = rateHz_ * std::pow(2.0f, rateCv * 2.0f);
                modFreq = std::clamp(modFreq, 0.001f, 100.0f);
                phaseStep = modFreq / sampleRate_;
            }
            pwPhase_ += phaseStep; pwPhase_ -= std::floor(pwPhase_); if (pwPhase_ < 0.0f) pwPhase_ = 0.0f;
            // `LFO::getNextSample` avanza antes de evaluar; la fase resultante es `pwPhase_`.
            val = (pwPhase_ < pulseWidth) ? 1.0f : -1.0f;
        }
        else val = PortBus::sanitizeSample(lfo_.getNextSample(rateCv * 2.0f));
        outputs[0].data[0][i] = bipolar_ ? val : (val * 0.5f + 0.5f);
    }
}

void ClockSyncModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void ClockSyncModule::reset() noexcept
{
    phase_ = 0.0;
    prevPlaying_ = false;
    prevReset_ = false;
}

void ClockSyncModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::clock_sync_bpm:
            bpm_ = std::clamp(value, 30.0f, 240.0f);
            break;
        case spec::ParamId::clock_sync_div:
            divIndex_ = std::clamp(static_cast<int>(std::lround(value)), 0, 5);
            break;
        case spec::ParamId::clock_sync_sync_host:
            syncToHost_ = (value >= 0.5f);
            break;
        default:
            break;
    }
}

void ClockSyncModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    static constexpr double kDivMult[6] = {0.25, 0.5, 1.0, 2.0, 4.0, 8.0};
    const double effBpm = (syncToHost_ && ctx.bpm > 10.0) ? ctx.bpm : static_cast<double>(bpm_);
    const double inc = (effBpm / 60.0) * kDivMult[divIndex_] / std::max(1000.0, sampleRate_);
    const float bpmCv = static_cast<float>((effBpm - 120.0) / 120.0);
    const bool playing = syncToHost_ ? ctx.transportPlaying : true;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));

    for (int p = 0; p < 4; ++p) outputs[p].activeChannels = 1;
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const bool startEdge = playing && !prevPlaying_;
        const bool resetIn = inputs ? (PortBus::sanitizeSample(inputs[0].data[0][i]) > 0.5f) : false;
        const bool resetRising = resetIn && !prevReset_;
        prevPlaying_ = playing;
        prevReset_ = resetIn;
        if (startEdge || resetRising) phase_ = 0.0;

        float clk = 0.0f;
        if (playing)
        {
            const double next = phase_ + inc;
            if (next >= 1.0 || startEdge || resetRising) clk = 1.0f;
            phase_ = next - std::floor(next);
        }

        outputs[0].data[0][i] = clk;
        outputs[1].data[0][i] = startEdge ? 1.0f : 0.0f;
        outputs[2].data[0][i] = playing ? 1.0f : 0.0f;
        outputs[3].data[0][i] = bpmCv;
    }
}

} // namespace abd::axmod::dsp
