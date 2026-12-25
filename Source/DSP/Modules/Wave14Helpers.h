#pragma once
#include "Modules/Wave14Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <array>
#include <cmath>
namespace abd::axmod::dsp::wave14modules_detail {

inline std::uint32_t blockSamples(const ProcessContext& ctx) noexcept
{
    return std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
}

inline float clamp01(float value) noexcept
{
    return std::clamp(value, 0.0f, 1.0f);
}

inline float noteToHz(float vOct, float semitones, float cents) noexcept
{
    const double note = 60.0 + static_cast<double>(semitones)
                        + static_cast<double>(cents) / 100.0
                        + static_cast<double>(vOct) * 12.0;
    return static_cast<float>(440.0 * std::exp2((note - 69.0) / 12.0));
}

inline int modSeqStepIndex(spec::ParamId param) noexcept
{
    switch (param)
    {
        case spec::ParamId::mod_seq_16_step1: return 0;
        case spec::ParamId::mod_seq_16_step2: return 1;
        case spec::ParamId::mod_seq_16_step3: return 2;
        case spec::ParamId::mod_seq_16_step4: return 3;
        case spec::ParamId::mod_seq_16_step5: return 4;
        case spec::ParamId::mod_seq_16_step6: return 5;
        case spec::ParamId::mod_seq_16_step7: return 6;
        case spec::ParamId::mod_seq_16_step8: return 7;
        case spec::ParamId::mod_seq_16_step9: return 8;
        case spec::ParamId::mod_seq_16_step10: return 9;
        case spec::ParamId::mod_seq_16_step11: return 10;
        case spec::ParamId::mod_seq_16_step12: return 11;
        case spec::ParamId::mod_seq_16_step13: return 12;
        case spec::ParamId::mod_seq_16_step14: return 13;
        case spec::ParamId::mod_seq_16_step15: return 14;
        case spec::ParamId::mod_seq_16_step16: return 15;
        default: return -1;
    }
}

} // namespace abd::axmod::dsp::wave14modules_detail
