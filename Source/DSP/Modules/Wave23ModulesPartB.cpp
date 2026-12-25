#include "Modules/Wave23Modules.h"
#include "Core/Polyphony.h"
#include <algorithm>
#include <cmath>
#include "Modules/Wave23Helpers.h"

namespace abd::axmod::dsp {
using namespace wave23modules_detail;

void ChaosLfoModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    reset();
}

void ChaosLfoModule::reset() noexcept
{
    x_ = 0.1;
    y_ = 0.0;
    z_ = 0.0;
}

void ChaosLfoModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::chaos_lfo_rate: rate_ = std::clamp(value, 0.01f, 10.0f); break;
        case spec::ParamId::chaos_lfo_chaos: chaos_ = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::chaos_lfo_damp: damp_ = std::clamp(value, 0.0f, 1.0f); break;
        default: break;
    }
}

void ChaosLfoModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    (void)inputs;
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    for (std::uint16_t out = 0; out < 3; ++out) outputs[out].activeChannels = 1;

    const double sigma = 6.0 + static_cast<double>(chaos_) * 14.0;
    const double rho = 12.0 + static_cast<double>(chaos_) * 16.0;
    const double beta = 8.0 / 3.0;
    const double dt = static_cast<double>(rate_) * blockSeconds(ctx, n) * 4.0
                      * (1.0 - 0.8 * static_cast<double>(damp_));

    // Integración de Euler sobre el atractor de Lorenz, con topes de seguridad.
    x_ = std::clamp(x_ + dt * sigma * (y_ - x_), -200.0, 200.0);
    y_ = std::clamp(y_ + dt * (x_ * (rho - z_) - y_), -200.0, 200.0);
    z_ = std::clamp(z_ + dt * (x_ * y_ - beta * z_), 0.0, 300.0);

    const float outX = static_cast<float>(std::tanh(x_ * 0.1)) * 0.9f;
    const float outY = static_cast<float>(std::tanh(y_ * 0.1)) * 0.9f;
    const float outZ = static_cast<float>(std::tanh((z_ - 25.0) * 0.08)) * 0.9f;

    for (std::uint32_t i = 0; i < n; ++i)
    {
        outputs[0].data[0][i] = outX;
        outputs[1].data[0][i] = outY;
        outputs[2].data[0][i] = outZ;
    }
}

// ------------------------------------------------------------ Matrix mixer 4x4 ---

void MatrixMixer4x4Module::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void MatrixMixer4x4Module::reset() noexcept
{
    gains_.fill(0.0f);
    for (int i = 0; i < 4; ++i) gains_[static_cast<std::size_t>(i * 4 + i)] = 1.0f;
}

void MatrixMixer4x4Module::setParam(spec::ParamId param, float value) noexcept
{
    int index = -1;
    switch (param)
    {
        case spec::ParamId::matrix_mixer_4x4_g11: index = 0; break;
        case spec::ParamId::matrix_mixer_4x4_g12: index = 1; break;
        case spec::ParamId::matrix_mixer_4x4_g13: index = 2; break;
        case spec::ParamId::matrix_mixer_4x4_g14: index = 3; break;
        case spec::ParamId::matrix_mixer_4x4_g21: index = 4; break;
        case spec::ParamId::matrix_mixer_4x4_g22: index = 5; break;
        case spec::ParamId::matrix_mixer_4x4_g23: index = 6; break;
        case spec::ParamId::matrix_mixer_4x4_g24: index = 7; break;
        case spec::ParamId::matrix_mixer_4x4_g31: index = 8; break;
        case spec::ParamId::matrix_mixer_4x4_g32: index = 9; break;
        case spec::ParamId::matrix_mixer_4x4_g33: index = 10; break;
        case spec::ParamId::matrix_mixer_4x4_g34: index = 11; break;
        case spec::ParamId::matrix_mixer_4x4_g41: index = 12; break;
        case spec::ParamId::matrix_mixer_4x4_g42: index = 13; break;
        case spec::ParamId::matrix_mixer_4x4_g43: index = 14; break;
        case spec::ParamId::matrix_mixer_4x4_g44: index = 15; break;
        default: break;
    }
    if (index >= 0) gains_[static_cast<std::size_t>(index)] = std::clamp(value, -1.0f, 1.0f);
}

void MatrixMixer4x4Module::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 4, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            for (std::uint32_t col = 0; col < 4; ++col)
            {
                float sum = 0.0f;
                for (std::uint32_t row = 0; row < 4; ++row)
                    sum += readInput(inputs, static_cast<std::uint16_t>(row), voice, i)
                           * gains_[static_cast<std::size_t>(row * 4 + col)];
                outputs[col].data[voice][i] = PortBus::sanitizeSample(sum);
            }
        }
    }
}

// ------------------------------------------------------------------ Quad VCA ---

void QuadVcaModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    (void)sampleRate;
    reset();
}

void QuadVcaModule::reset() noexcept { levels_.fill(0.8f); }

void QuadVcaModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::quad_vca_level_1: levels_[0] = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::quad_vca_level_2: levels_[1] = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::quad_vca_level_3: levels_[2] = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::quad_vca_level_4: levels_[3] = std::clamp(value, 0.0f, 1.0f); break;
        case spec::ParamId::quad_vca_response: response_ = (value >= 0.5f) ? 1 : 0; break;
        default: break;
    }
}

void QuadVcaModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 8);
    setOutputChannels(outputs, 5, channels);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        for (std::uint32_t i = 0; i < n; ++i)
        {
            float mix = 0.0f;
            for (std::uint32_t ch = 0; ch < 4; ++ch)
            {
                const float cv = std::clamp(readInput(inputs, static_cast<std::uint16_t>(4 + ch), voice, i), 0.0f, 1.0f);
                const float shaped = (response_ == 1) ? (cv * cv) : cv;
                const float value = readInput(inputs, static_cast<std::uint16_t>(ch), voice, i)
                                    * levels_[ch] * shaped;
                outputs[ch].data[voice][i] = PortBus::sanitizeSample(value);
                mix += value;
            }
            outputs[4].data[voice][i] = PortBus::sanitizeSample(mix * 0.5f);
        }
    }
}

// ---------------------------------------------------------------- Sub octave ---

} // namespace abd::axmod::dsp
