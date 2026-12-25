#include "Modules/Wave28MutableModules.h"
#include "Modules/Wave28Helpers.h"
#include "Modules/Wave28GridsPatterns.h"

namespace abd::axmod::dsp {
using namespace wave28_detail;

void MiRipplesModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MiRipplesModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void MiRipplesModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_ripples_cutoff: cutoff_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_ripples_resonance: resonance_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_ripples_drive: drive_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void MiRipplesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 4);
    setOutputChannels(outputs, 3, channels);

    const double sr = sampleRate_;
    const float cutoffN = cutoff_ * (1.0f / 127.0f);
    const float resN = resonance_ * (1.0f / 127.0f);
    const float driveN = drive_ * (1.0f / 127.0f);
    const double oversampled = sr * 2.0;

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const double cv = static_cast<double>(readInput(inputs, 1, voice, 0))
            + static_cast<double>(readInput(inputs, 2, voice, 0));
        const double fc = std::clamp(20.0 * std::pow(2.0, static_cast<double>(cutoffN) * 9.0) * std::exp2(cv),
                                     15.0, sr * 0.45);
        const float g = static_cast<float>(1.0 - std::exp(-kTwoPi * fc / oversampled));
        const float k = std::clamp(resN * 3.7f + readInput(inputs, 3, voice, 0) * 3.7f, 0.0f, 3.9f);
        const float driveGain = 1.0f + driveN * 6.0f;
        const float trim = 1.0f / (1.0f + k * 0.18f);

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float in = readInput(inputs, 0, voice, i) * driveGain;
            for (int os = 0; os < 2; ++os)
            {
                const float u = std::tanh(in - k * st.y4);
                st.y1 += g * (u - st.y1);
                st.y2 += g * (st.y1 - st.y2);
                st.y3 += g * (st.y2 - st.y3);
                st.y4 += g * (st.y3 - st.y4);
            }
            outputs[0].data[voice][i] = PortBus::sanitizeSample(st.y4 * trim);
            outputs[1].data[voice][i] = PortBus::sanitizeSample(st.y2 * trim);
            outputs[2].data[voice][i] = PortBus::sanitizeSample((st.y2 - st.y4) * 1.5f * trim);
        }
    }
}

namespace {

using namespace grids;

// avrlib U8Mix: (a * (255 - balance) + b * balance) >> 8.
inline std::uint8_t gridsMix(std::uint8_t a, std::uint8_t b, std::uint8_t balance) noexcept
{
    const int mixed = static_cast<int>(a) * (255 - static_cast<int>(balance))
        + static_cast<int>(b) * static_cast<int>(balance);
    return static_cast<std::uint8_t>(mixed >> 8);
}

// grids/pattern_generator.cc ReadDrumMap: bilinear blend of the four nodes.
inline std::uint8_t gridsReadDrumMap(std::uint8_t step, std::uint8_t instrument,
                                     std::uint8_t x, std::uint8_t y) noexcept
{
    const std::uint8_t i = x >> 6;
    const std::uint8_t j = y >> 6;
    const std::uint8_t* a = kGridsDrumMap[i][j];
    const std::uint8_t* b = kGridsDrumMap[i + 1][j];
    const std::uint8_t* c = kGridsDrumMap[i][j + 1];
    const std::uint8_t* d = kGridsDrumMap[i + 1][j + 1];
    const std::uint8_t offset = static_cast<std::uint8_t>(instrument * 32u + step);
    const std::uint8_t xf = static_cast<std::uint8_t>((x << 2) & 0xFF);
    const std::uint8_t yf = static_cast<std::uint8_t>((y << 2) & 0xFF);
    return gridsMix(gridsMix(a[offset], b[offset], xf),
                    gridsMix(c[offset], d[offset], xf), yf);
}

} // namespace

// ------------------------------------------------------------------ mi_grids ---

void MiGridsModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MiGridsModule::reset() noexcept
{
    pulse_.fill(0);
    perturb_.fill(0);
    phase_ = 1.0; // the first internal tick lands on step 0
    step_ = kSteps - 1u;
    rng_ = 0x5EED1234u;
    accent_ = 0.0f;
    prevClock_ = 0.0f;
    prevReset_ = 0.0f;
    externalClock_ = false; // manda el interno hasta que llegue un flanco externo
}

void MiGridsModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_grids_x: x_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_grids_y: y_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_grids_chaos: chaos_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_grids_dens_1: density_[0] = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_grids_dens_2: density_[1] = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_grids_dens_3: density_[2] = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void MiGridsModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 4, 1);

    const double sr = sampleRate_;
    const double ticksPerSecond = (ctx.bpm > 1.0 ? ctx.bpm : 120.0) / 60.0 * 8.0;
    const std::uint32_t gateSamples = static_cast<std::uint32_t>(0.003 * sr);
    // Grids works with 8-bit knobs; this module exposes 0..127.
    const auto to8 = [](float value) noexcept {
        return static_cast<std::uint8_t>(std::clamp(value * (255.0f / 127.0f), 0.0f, 255.0f));
    };
    const std::uint8_t gridX = to8(x_);
    const std::uint8_t gridY = to8(y_);
    const std::uint8_t randomness = static_cast<std::uint8_t>(to8(chaos_) >> 2);
    const std::uint8_t density[kTracks] = { to8(density_[0]), to8(density_[1]), to8(density_[2]) };

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float clock = readInput(inputs, 0, 0, i);
        const float reset = readInput(inputs, 1, 0, i);
        if (reset > 0.5f && prevReset_ <= 0.5f)
        {
            // Reset transparente, como el firmware actual: fija el paso sin
            // disparar y reinicia la fase para que el compas vuelva a empezar
            // en el siguiente pulso (clock.Reset() en grids.cc).
            step_ = kSteps - 1u;
            pulse_.fill(0);
            accent_ = 0.0f;
            phase_ = 0.0;
        }
        prevReset_ = reset;

        // Como en grids.cc, reloj externo y reloj interno son excluyentes: en
        // cuanto llega un flanco manda el externo (si deja de llegar, la
        // secuencia se queda quieta, igual que Grids en modo reloj externo).
        bool tick = false;
        if (clock > 0.5f && prevClock_ <= 0.5f)
        {
            tick = true;
            externalClock_ = true;
        }
        prevClock_ = clock;
        if (!externalClock_)
        {
            phase_ += ticksPerSecond / sr;
            if (phase_ >= 1.0)
            {
                phase_ -= 1.0;
                tick = true;
            }
        }

        if (tick)
        {
            step_ = (step_ + 1u) % kSteps;
            accent_ = 0.0f;
            // Grids fixes one perturbation per track at the start of every bar.
            if (step_ == 0)
            {
                for (std::uint32_t track = 0; track < kTracks; ++track)
                    perturb_[track] = static_cast<std::uint8_t>(
                        ((nextWord(rng_) >> 24) * randomness) >> 8);
            }
            for (std::uint32_t track = 0; track < kTracks; ++track)
            {
                // ReadDrumMap: bilinear blend of the four surrounding nodes,
                // then the pattern's random perturbation and density threshold.
                int level = gridsReadDrumMap(static_cast<std::uint8_t>(step_),
                                             static_cast<std::uint8_t>(track), gridX, gridY);
                const int perturbation = perturb_[track];
                if (level < 255 - perturbation) level += perturbation;
                else level = 255;
                const int threshold = 255 - static_cast<int>(density[track]);
                if (level > threshold)
                {
                    pulse_[track] = gateSamples;
                    if (level > 192)
                        accent_ = std::max(accent_, static_cast<float>(level) * (1.0f / 255.0f));
                }
            }
        }

        outputs[0].data[0][i] = pulse_[0] > 0u ? 1.0f : 0.0f;
        outputs[1].data[0][i] = pulse_[1] > 0u ? 1.0f : 0.0f;
        outputs[2].data[0][i] = pulse_[2] > 0u ? 1.0f : 0.0f;
        outputs[3].data[0][i] = PortBus::sanitizeSample(accent_);
        for (std::uint32_t track = 0; track < kTracks; ++track)
            if (pulse_[track] > 0u) --pulse_[track];
    }
}

} // namespace abd::axmod::dsp
