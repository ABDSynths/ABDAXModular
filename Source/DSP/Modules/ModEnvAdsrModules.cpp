#include "Modules/Wave1Modules.h"
#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

namespace {

constexpr float kAttackMaxSec = 10.0f;
constexpr float kDecayMaxSec = 10.0f;
constexpr float kReleaseMaxSec = 15.0f;

// El spec guarda los tiempos en segundos con curva cubica; este es el mismo
// mapeo al 0..1 del envelope que usa el editor. maxSec siempre supera 0.001 s
// (10 s ataque/decay y 15 s release), asi que el divisor no necesita guarda.
float secToNorm(float sec, float maxSec) noexcept
{
    return std::cbrt(std::clamp((sec - 0.001f) / (maxSec - 0.001f), 0.0f, 1.0f));
}

// Un CV bipolar multiplica el tiempo por 2^cv: +1 lo dobla y -1 lo parte a la mitad.
float timeModFactor(float cv) noexcept
{
    return std::exp2(std::clamp(cv, -1.0f, 1.0f));
}

} // namespace

// Envolvente Eurorack generica en segundos (0.001..10/15 s, modulación CV por octava).
// No usa seleccion de tabla DualCurveAdsr por diseño; las envolventes calibradas por
// hardware (Sys1mEnvModule y Sys1mPitchEnvModule en Sys1mModules.h) si la comparten.
void AdsrModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    for (auto& env : env_) env.prepare(sampleRate);
    reset();
}

void AdsrModule::reset() noexcept
{
    for (auto& env : env_) env.reset();
    prevGate_.fill(0.0f);
    prevRetrig_.fill(0.0f);
    cvValid_.fill(false);
    timesDirty_.fill(true);
    lastChannels_ = 1;
}

void AdsrModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::adsr_attack:
            attackSec_ = std::clamp(value, 0.001f, kAttackMaxSec);
            break;
        case spec::ParamId::adsr_decay:
            decaySec_ = std::clamp(value, 0.001f, kDecayMaxSec);
            break;
        case spec::ParamId::adsr_sustain:
            sustain_ = std::clamp(value, 0.0f, 1.0f);
            break;
        case spec::ParamId::adsr_release:
            releaseSec_ = std::clamp(value, 0.001f, kReleaseMaxSec);
            break;
        default:
            return;
    }
    // El siguiente proceso reaplica los tiempos con los CV reales: no se toca el
    // envelope de todas las voces en el hilo de control.
    timesDirty_.fill(true);
}

// Los CV de tiempo entran en octavas y el de sustain se suma al nivel. El
// envelope recalcula sus pendientes sin tocar el nivel ni la etapa actuales, asi
// que se puede refrescar en cada bloque sin cortar la envolvente.
void AdsrModule::applyTimes(std::size_t channel, float attackCv, float decayCv,
                            float sustainCv, float releaseCv) noexcept
{
    auto& env = env_[channel];
    // Los cuatro valores llegan en el mismo bloque: una sola actualizacion de pendientes.
    env.setTimes(
        secToNorm(attackSec_ * timeModFactor(attackCv), kAttackMaxSec),
        secToNorm(decaySec_ * timeModFactor(decayCv), kDecayMaxSec),
        std::clamp(sustain_ + sustainCv, 0.0f, 1.0f),
        secToNorm(releaseSec_ * timeModFactor(releaseCv), kReleaseMaxSec));
}

void AdsrModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (!outputs) return;
    const std::uint32_t n = std::min<std::uint32_t>(ctx.numSamples, static_cast<std::uint32_t>(kSubBlockSize));
    const std::uint32_t channels = polyVoiceCount(inputs, 2);
    setOutputChannels(outputs, 2, channels);

    if (channels < lastChannels_)
    {
        for (std::uint32_t v = channels; v < lastChannels_; ++v)
        {
            env_[v].reset();
            prevGate_[v] = 0.0f;
            prevRetrig_[v] = 0.0f;
        }
    }
    lastChannels_ = channels;

    // El refresco es por bloque y por voz: solo recalcula pendientes cuando un CV
    // cambio o un mando se movio; con los CV quietos no hay trabajo de exp/cbrt.
    for (std::uint32_t channel = 0; channel < channels; ++channel)
    {
        auto& env = env_[channel];
        const float attackCv = inputs ? readVoiceSample(inputs[2], channel, 0) : 0.0f;
        const float decayCv = inputs ? readVoiceSample(inputs[3], channel, 0) : 0.0f;
        const float sustainCv = inputs ? readVoiceSample(inputs[4], channel, 0) : 0.0f;
        const float releaseCv = inputs ? readVoiceSample(inputs[5], channel, 0) : 0.0f;
        auto& cached = cvCache_[channel];
        const bool cvChanged = !cvValid_[channel] || cached[0] != attackCv || cached[1] != decayCv
                            || cached[2] != sustainCv || cached[3] != releaseCv;
        if (timesDirty_[channel] || cvChanged)
        {
            cached[0] = attackCv;
            cached[1] = decayCv;
            cached[2] = sustainCv;
            cached[3] = releaseCv;
            cvValid_[channel] = true;
            timesDirty_[channel] = false;
            applyTimes(channel, attackCv, decayCv, sustainCv, releaseCv);
        }
        for (std::uint32_t i = 0; i < n; ++i)
        {
            const float gate = inputs ? readVoiceSample(inputs[0], channel, i) : 0.0f;
            const float retrig = inputs ? readVoiceSample(inputs[1], channel, i) : 0.0f;

            if ((gate > 0.5f && prevGate_[channel] <= 0.5f) ||
                (retrig > 0.5f && prevRetrig_[channel] <= 0.5f && gate > 0.5f))
            {
                env.noteOn(1.0f);
            }
            else if (gate <= 0.5f && prevGate_[channel] > 0.5f)
            {
                env.noteOff();
            }
            prevGate_[channel] = gate;
            prevRetrig_[channel] = retrig;

            const float level = PortBus::sanitizeSample(env.getNextSample());
            outputs[0].data[channel][i] = level;
            outputs[1].data[channel][i] = 1.0f - level;
        }
    }
}

} // namespace abd::axmod::dsp
