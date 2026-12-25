#include "Modules/Wave28MutableModules.h"
#include "Modules/Wave28Helpers.h"
#include "Modules/Wave28GridsPatterns.h"

namespace abd::axmod::dsp {
using namespace wave28_detail;

void MiMarblesModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MiMarblesModule::reset() noexcept
{
    reg_.fill(0.5f);
    phase_ = 0.0;
    x_ = 0.0f;
    y_ = 0.0f;
    regPos_ = 0;
    tPulse_ = 0;
    prevClock_ = 0.0f;
    rng_ = 0x2545F491u;
}

void MiMarblesModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_marbles_rate: rate_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_marbles_deja_vu: dejaVu_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_marbles_spread: spread_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_marbles_bias: bias_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_marbles_steps: steps_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void MiMarblesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    setOutputChannels(outputs, 3, 1);

    const double sr = sampleRate_;
    const float sp = spread_ * (1.0f / 127.0f);
    const float bn = bias_ * (1.0f / 127.0f);
    const double rateHz = 0.25 * std::pow(64.0, static_cast<double>(rate_) / 127.0);
    const float levelCount = 1.0f + std::round((steps_ * (1.0f / 127.0f)) * 23.0f);
    const float slewCoeff = 0.0015f + (1.0f - sp) * 0.03f;
    const std::uint32_t pulseWidth = static_cast<std::uint32_t>(0.004 * sr);

    for (std::uint32_t i = 0; i < n; ++i)
    {
        const float clock = readInput(inputs, 0, 0, i);
        bool tick = clock > 0.5f && prevClock_ <= 0.5f;
        prevClock_ = clock;

        phase_ += rateHz / sr;
        if (phase_ >= 1.0)
        {
            phase_ -= 1.0;
            tick = true;
        }

        if (tick)
        {
            // DEJA VU: with probability d the register returns the value it
            // holds; otherwise a fresh draw replaces it (Marbles' shift
            // register behaviour).
            const float d = dejaVu_ * (1.0f / 127.0f);
            float value = (random01(rng_) < d) ? reg_[regPos_] : random01(rng_);
            reg_[regPos_] = value;
            regPos_ = (regPos_ + 1u) % kRegisterSize;

            // Bias skews the uniform draw; spread blends between the bias
            // centre and the full -1..1 excursion.
            const float shaped = (bn < 0.5f)
                ? std::pow(value, 1.0f + (0.5f - bn) * 6.0f)
                : 1.0f - std::pow(1.0f - value, 1.0f + (bn - 0.5f) * 6.0f);
            const float center = bn * 2.0f - 1.0f;
            float normalized = center + sp * ((shaped * 2.0f - 1.0f) - center);
            if (levelCount >= 2.0f)
            {
                normalized = std::round(normalized * (levelCount - 1.0f) * 0.5f) * 2.0f / (levelCount - 1.0f);
            }
            x_ = normalized * 5.0f;
            if (random01(rng_) < 0.2f + 0.8f * sp) tPulse_ = pulseWidth;
        }

        y_ += slewCoeff * (x_ - y_);
        if (tPulse_ > 0u) --tPulse_;

        outputs[0].data[0][i] = tPulse_ > 0u ? 1.0f : 0.0f;
        outputs[1].data[0][i] = PortBus::sanitizeSample(x_);
        outputs[2].data[0][i] = PortBus::sanitizeSample(y_);
    }
}

// ------------------------------------------------------------------ mi_tides ---

void MiTidesModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = sampleRate > 1000.0 ? sampleRate : 48000.0;
    reset();
}

void MiTidesModule::reset() noexcept
{
    state_.fill(VoiceState{});
}

void MiTidesModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_tides_mode: mode_ = std::clamp(value, 0.0f, 2.0f); break;
        case spec::ParamId::mi_tides_range: range_ = std::clamp(value, 0.0f, 3.0f); break;
        case spec::ParamId::mi_tides_frequency: frequency_ = std::clamp(value, -5.0f, 5.0f); break;
        case spec::ParamId::mi_tides_shape: shape_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_tides_slope: slope_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_tides_smoothness: smoothness_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_tides_shift: shift_ = std::clamp(value, 0.0f, 127.0f); break;
        default: break;
    }
}

void MiTidesModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    const std::uint32_t channels = polyVoiceCount(inputs, 3);
    setOutputChannels(outputs, 4, channels);

    const double sr = sampleRate_;
    const int mode = static_cast<int>(std::lround(mode_));
    static constexpr double kRangeHz[4] = { 0.1, 0.5, 2.0, 20.0 };
    const double baseHz = kRangeHz[static_cast<std::uint32_t>(std::clamp(range_, 0.0f, 3.0f))];
    const float shapeN = shape_ * (1.0f / 127.0f);
    const float slopeN = slope_ * (1.0f / 127.0f);
    const float shiftN = shift_ * (1.0f / 127.0f);
    const double smoothTau = 0.0005 * std::pow(200.0, static_cast<double>(smoothness_) / 127.0);
    const float smoothCoeff = static_cast<float>(1.0 - std::exp(-1.0 / (smoothTau * sr)));
    const double exponent = std::pow(4.0, 0.5 - static_cast<double>(shapeN));

    const auto shapedPhase = [&](double phase) {
        const double rise = 0.05 + 0.9 * static_cast<double>(slopeN);
        double q = phase < rise ? phase / rise : 1.0 - (phase - rise) / (1.0 - rise);
        q = std::pow(std::clamp(q, 0.0, 1.0), exponent);
        return static_cast<float>(q);
    };

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceState& st = state_[voice];
        const float freqCv = readInput(inputs, 2, voice, 0);
        const double hz = std::clamp(baseHz * std::exp2(static_cast<double>(frequency_)
            + static_cast<double>(freqCv)), 0.001, sr * 0.4);
        const double inc = hz / sr;

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float trig = readInput(inputs, 0, voice, i);
            const float clock = readInput(inputs, 1, voice, i);
            const bool gate = trig > 0.5f;
            const bool clockEdge = clock > 0.5f && st.prevClock <= 0.5f;
            st.prevClock = clock;

            switch (mode)
            {
                case 0: // AD: one shot per trigger.
                    if (gate && st.prevTrig <= 0.5f) { st.phase = 0.0; st.running = true; }
                    if (st.running)
                    {
                        st.phase += inc;
                        if (st.phase >= 1.0) { st.phase = 1.0; st.running = false; }
                    }
                    break;
                case 1: // AR: rise while the gate is high, fall when it opens.
                    if (gate) st.phase += inc;
                    else st.phase -= inc * 0.5;
                    st.phase = std::clamp(st.phase, 0.0, 1.0);
                    break;
                default: // Loop: free running, resynced by the clock.
                    if (clockEdge) st.phase = 0.0;
                    st.phase = wrap01(st.phase + inc);
                    break;
            }
            st.prevTrig = trig;

            const float target = shapedPhase(st.phase);
            st.smooth += smoothCoeff * (target - st.smooth);
            const float env = std::clamp(st.smooth, 0.0f, 1.0f);
            const float shifted = shapedPhase(wrap01(st.phase + static_cast<double>(shiftN)));

            outputs[0].data[voice][i] = PortBus::sanitizeSample(env);
            outputs[1].data[voice][i] = PortBus::sanitizeSample(2.0f * env - 1.0f);
            outputs[2].data[voice][i] = PortBus::sanitizeSample(1.0f - env);
            outputs[3].data[voice][i] = PortBus::sanitizeSample(2.0f * shifted - 1.0f);
        }
    }
}

} // namespace abd::axmod::dsp
