#include "Modules/FxRackIoModule.h"

#include <algorithm>

namespace abd::axmod::dsp {

namespace {
constexpr std::uint16_t kFxRackIoInputs = 6;   // in_l, in_r, send_1..4
constexpr std::uint16_t kFxRackIoOutputs = 10; // out_l, out_r, ret_1l..ret_4r
} // namespace

void FxRackIoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    chassis_.prepare(sampleRate);
}

void FxRackIoModule::reset() noexcept
{
    chassis_.reset();
}

void FxRackIoModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::fx_rack_io_mode:
            mode_ = (value >= 0.5f) ? 1 : 0;
            break;
        case spec::ParamId::fx_rack_io_dry:
            dry_ = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_send_1:
            send_[0] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_send_2:
            send_[1] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_send_3:
            send_[2] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_send_4:
            send_[3] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_return_1:
            ret_[0] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_return_2:
            ret_[1] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_return_3:
            ret_[2] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_return_4:
            ret_[3] = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::fx_rack_io_bypass:
            bypass_ = (value >= 0.5f);
            break;
        default:
            break;
    }
}

void FxRackIoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;

    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    for (std::uint16_t p = 0; p < kFxRackIoOutputs; ++p)
    {
        outputs[p].activeChannels = 1;
        for (std::uint32_t i = 0; i < n; ++i) outputs[p].data[0][i] = 0.0f;
    }
    if (n == 0) return;

    std::array<float, kSubBlockSize> inL {};
    std::array<float, kSubBlockSize> inR {};
    for (std::uint32_t i = 0; i < n; ++i)
    {
        inL[i] = inputs ? PortBus::sanitizeSample(inputs[0].data[0][i]) : 0.0f;
        inR[i] = inputs ? PortBus::sanitizeSample(inputs[1].data[0][i]) : 0.0f;
    }

    if (mode_ == 0)
    {
        if (!bypass_)
            chassis_.processStereo(inL.data(), inR.data(), static_cast<int>(n));
        for (std::uint32_t i = 0; i < n; ++i)
        {
            outputs[0].data[0][i] = PortBus::sanitizeSample(inL[i]);
            outputs[1].data[0][i] = PortBus::sanitizeSample(inR[i]);
        }
        return;
    }

    if (bypass_)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            outputs[0].data[0][i] = PortBus::sanitizeSample(inL[i] * dry_);
            outputs[1].data[0][i] = PortBus::sanitizeSample(inR[i] * dry_);
        }
        return;
    }

    const float* sendIn[4] {};
    for (std::uint16_t b = 0; b < 4; ++b)
        sendIn[b] = inputs ? inputs[2 + b].data[0] : nullptr;

    float* retL[4] {};
    float* retR[4] {};
    for (std::uint16_t b = 0; b < 4; ++b)
    {
        retL[b] = outputs[2 + b * 2].data[0];
        retR[b] = outputs[3 + b * 2].data[0];
    }

    abd::dsp::PolymorphicFxChassis::MultiBusParams p {};
    p.dry = dry_;
    for (std::uint16_t b = 0; b < 4; ++b)
    {
        p.send[b] = send_[b];
        p.ret[b] = ret_[b];
    }

    chassis_.processMultiBus(inL.data(), inR.data(), sendIn, retL, retR,
                             outputs[0].data[0], outputs[1].data[0], p, static_cast<int>(n));

    for (std::uint16_t port = 0; port < kFxRackIoOutputs; ++port)
        for (std::uint32_t i = 0; i < n; ++i)
            outputs[port].data[0][i] = PortBus::sanitizeSample(outputs[port].data[0][i]);
}

} // namespace abd::axmod::dsp
