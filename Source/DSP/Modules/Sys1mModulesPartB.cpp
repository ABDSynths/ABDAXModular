#include "Modules/Sys1mModules.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

namespace {
inline float readMonoPort(const PortBus* inputs, int portIdx, std::uint32_t i) noexcept
{
    if (!inputs) return 0.0f;
    return PortBus::sanitizeSample(inputs[portIdx].data[0][i]);
}
} // namespace

void Sys1mAmpModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    toneCrusher_.prepare(sampleRate);
    toneCrusher_.setParameters((tonePct_ + 100.0f) * 0.005f, crusherPct_ * 0.01f);
}

void Sys1mAmpModule::reset() noexcept
{
    toneCrusher_.reset();
    toneCrusher_.setParameters((tonePct_ + 100.0f) * 0.005f, crusherPct_ * 0.01f);
}

void Sys1mAmpModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_amp_level: level_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_amp_cv_amt: cvAmt_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::sys1m_amp_tone: tonePct_ = std::clamp(value, -100.0f, 100.0f); break;
        case spec::ParamId::sys1m_amp_crusher: crusherPct_ = std::clamp(value, 0.0f, 100.0f); break;
        default: break;
    }
}

void Sys1mAmpModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;

    float bufL[kSubBlockSize]{};
    float bufR[kSubBlockSize]{};
    const std::uint32_t inCh = inputs ? std::max<std::uint32_t>(1u, inputs[0].activeChannels) : 1u;
    const std::uint32_t envCh = inputs ? inputs[1].activeChannels : 0u;
    float toneCvSum = 0.0f;
    float crushCvSum = 0.0f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        float sum = 0.0f;
        if (inputs)
        {
            for (std::uint32_t ch = 0; ch < inCh; ++ch)
            {
                const float sig = PortBus::sanitizeSample(inputs[0].data[ch][i]);
                const std::uint32_t ec = (envCh > 1 && ch < envCh) ? ch : 0u;
                const float ampCv = PortBus::sanitizeSample(inputs[1].data[ec][i]);
                const float envGain = std::clamp(1.0f - cvAmt_ + cvAmt_ * ampCv, 0.0f, 1.5f);
                sum += sig * envGain;
            }
            toneCvSum += readMonoPort(inputs, 2, i);
            crushCvSum += readMonoPort(inputs, 3, i);
        }
        const float v = sum * level_;
        bufL[i] = v;
        bufR[i] = v;
    }

    const float invN = n > 0 ? 1.0f / static_cast<float>(n) : 0.0f;
    const float toneNorm = std::clamp((tonePct_ + 100.0f) * 0.005f + toneCvSum * invN * 0.5f, 0.0f, 1.0f);
    const float crushNorm = std::clamp(crusherPct_ * 0.01f + crushCvSum * invN * 0.5f, 0.0f, 1.0f);
    toneCrusher_.setParameters(toneNorm, crushNorm);
    toneCrusher_.process(bufL, bufR, bufL, bufR, static_cast<int>(n));

    for (std::uint32_t i = 0; i < n; ++i)
        outputs[0].data[0][i] = PortBus::sanitizeSample(0.5f * (bufL[i] + bufR[i]));
}

void Sys1mScatterModule::prepare(double sampleRate, std::uint32_t) noexcept { scatter_.prepare(sampleRate); }
void Sys1mScatterModule::reset() noexcept { scatter_.reset(); }

void Sys1mScatterModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::sys1m_scatter_type: type_ = std::clamp(static_cast<int>(std::lround(value)), 0, 10); break;
        case spec::ParamId::sys1m_scatter_depth: depth_ = std::clamp(static_cast<int>(std::lround(value)), 0, 10); break;
        case spec::ParamId::sys1m_scatter_bpm: bpm_ = std::clamp(value, 40.0f, 240.0f); break;
        default: break;
    }
}

void Sys1mScatterModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    outputs[0].activeChannels = 1;
    outputs[1].activeChannels = 1;
    float bufL[kSubBlockSize]{};
    float bufR[kSubBlockSize]{};
    int depSum = 0;
    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float l = readMonoPort(inputs, 0, i);
        const float r = inputs ? readMonoPort(inputs, 1, i) : l;
        bufL[i] = l;
        bufR[i] = (std::abs(r) > 1e-7f) ? r : l;
        depSum += static_cast<int>(std::lround(readMonoPort(inputs, 2, i) * 5.0f));
    }
    const int effDepth = std::clamp(depth_ + (n > 0 ? depSum / static_cast<int>(n) : 0), 0, 10);
    scatter_.processBlock(bufL, bufR, static_cast<int>(n), type_, effDepth, bpm_);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        outputs[0].data[0][i] = PortBus::sanitizeSample(bufL[i]);
        outputs[1].data[0][i] = PortBus::sanitizeSample(bufR[i]);
    }
}

std::shared_ptr<IModuleDsp> createSys1mModule(spec::ModuleId id)
{
    switch (id)
    {
        case spec::ModuleId::sys1m_osc: return std::make_shared<Sys1mOscModule>();
        case spec::ModuleId::sys1m_vcf: return std::make_shared<Sys1mVcfModule>();
        case spec::ModuleId::sys1m_lfo: return std::make_shared<Sys1mLfoModule>();
        case spec::ModuleId::sys1m_amp: return std::make_shared<Sys1mAmpModule>();
        case spec::ModuleId::sys1m_scatter: return std::make_shared<Sys1mScatterModule>();
        default: return nullptr;
    }
}

} // namespace abd::axmod::dsp
