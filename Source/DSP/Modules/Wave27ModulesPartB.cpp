#include "Modules/Wave27Modules.h"
#include "Modules/Wave27Helpers.h"

namespace abd::axmod::dsp {
using namespace wave27_detail;

void FilterBankModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void FilterBankModule::reset() noexcept
{
    for (auto& v : state_)
        for (auto& b : v) b = {};
}

void FilterBankModule::setParam(spec::ParamId param, float value) noexcept
{
    const float g = std::clamp(value, 0.0f, 2.0f);
    switch (param)
    {
        case spec::ParamId::filter_bank_b50: gains_[0] = g; break;
        case spec::ParamId::filter_bank_b75: gains_[1] = g; break;
        case spec::ParamId::filter_bank_b110: gains_[2] = g; break;
        case spec::ParamId::filter_bank_b170: gains_[3] = g; break;
        case spec::ParamId::filter_bank_b250: gains_[4] = g; break;
        case spec::ParamId::filter_bank_b380: gains_[5] = g; break;
        case spec::ParamId::filter_bank_b570: gains_[6] = g; break;
        case spec::ParamId::filter_bank_b850: gains_[7] = g; break;
        case spec::ParamId::filter_bank_b1300: gains_[8] = g; break;
        case spec::ParamId::filter_bank_b1900: gains_[9] = g; break;
        case spec::ParamId::filter_bank_b2900: gains_[10] = g; break;
        case spec::ParamId::filter_bank_b4200: gains_[11] = g; break;
        case spec::ParamId::filter_bank_b6400: gains_[12] = g; break;
        case spec::ParamId::filter_bank_b8300: gains_[13] = g; break;
        case spec::ParamId::filter_bank_bypass: bypass_ = value >= 0.5f; break;
        default: break;
    }
}

void FilterBankModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const auto n = blockSamples(ctx);
    const auto voices = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = voices;

    for (std::uint32_t v = 0; v < voices; ++v)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float x = readIn(inputs, 0, v, i);
            if (bypass_)
            {
                outputs[0].data[v][i] = x;
                continue;
            }
            float sum = 0.0f;
            for (int b = 0; b < kBands; ++b)
            {
                const float bp = svfBandpass(x, kBankFreqs[b], 4.0f, sampleRate_, state_[v][b].ic1eq, state_[v][b].ic2eq);
                sum += bp * gains_[b];
            }
            outputs[0].data[v][i] = sum * 0.35f;
        }
    }
}

// ── note_detect ──────────────────────────────────────────────────────────────

void NoteDetectModule::reset() noexcept
{
    prevMatch_.fill(false);
    lastVel_.fill(0.0f);
    relVel_.fill(0.0f);
}

void NoteDetectModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::note_detect_note)
        targetNote_ = std::clamp(static_cast<int>(std::lround(value)), 0, 127);
}

void NoteDetectModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const auto n = blockSamples(ctx);
    const auto voices = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = voices;
    outputs[1].activeChannels = voices;
    outputs[2].activeChannels = voices;

    for (std::uint32_t v = 0; v < voices; ++v)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitch = readIn(inputs, 0, v, i);
            const bool gateIn = readIn(inputs, 1, v, i) > 0.5f;
            const float velIn = readIn(inputs, 2, v, i);
            const int midiNote = std::clamp(static_cast<int>(std::lround(60.0f + pitch * 12.0f)), 0, 127);
            const bool match = gateIn && (midiNote == targetNote_);
            if (match)
                lastVel_[v] = velIn > 0.0f ? velIn : 1.0f;
            else if (prevMatch_[v])
                relVel_[v] = lastVel_[v];

            prevMatch_[v] = match;
            outputs[0].data[v][i] = match ? 1.0f : 0.0f;
            outputs[1].data[v][i] = match ? lastVel_[v] : 0.0f;
            outputs[2].data[v][i] = relVel_[v];
        }
    }
}

// ── keyb_split ───────────────────────────────────────────────────────────────

void KeybSplitModule::setParam(spec::ParamId param, float value) noexcept
{
    if (param == spec::ParamId::keyb_split_lower)
        lower_ = std::clamp(static_cast<int>(std::lround(value)), 0, 127);
    else if (param == spec::ParamId::keyb_split_upper)
        upper_ = std::clamp(static_cast<int>(std::lround(value)), 0, 127);
}

void KeybSplitModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const auto n = blockSamples(ctx);
    const auto voices = polyVoiceCount(inputs, 1);
    outputs[0].activeChannels = voices;
    outputs[1].activeChannels = voices;
    outputs[2].activeChannels = voices;

    const int lo = std::min(lower_, upper_);
    const int hi = std::max(lower_, upper_);

    for (std::uint32_t v = 0; v < voices; ++v)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float pitch = readIn(inputs, 0, v, i);
            const float gate = readIn(inputs, 1, v, i);
            const float vel = readIn(inputs, 2, v, i);
            const int midiNote = std::clamp(static_cast<int>(std::lround(60.0f + pitch * 12.0f)), 0, 127);
            const bool inRange = midiNote >= lo && midiNote <= hi;

            outputs[0].data[v][i] = inRange ? pitch : 0.0f;
            outputs[1].data[v][i] = inRange ? gate : 0.0f;
            outputs[2].data[v][i] = inRange ? vel : 0.0f;
        }
    }
}

} // namespace abd::axmod::dsp
