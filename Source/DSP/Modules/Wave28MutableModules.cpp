#include "Modules/Wave28MutableModules.h"

#include "Modules/Wave28GridsPatterns.h"

#include "Core/Polyphony.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstdio>
#include <cstdint>

#include "Modules/Wave28Helpers.h"

namespace abd::axmod::dsp {

using namespace wave28_detail;
namespace {

inline constexpr double kPlaitsRate = 47872.34;

// Bessel I0 por serie: la ventana Kaiser del interpolador evita depender de
// std::cyl_bessel_i, que no esta en todos los toolchains del proyecto.
double besselI0(double z) noexcept
{
    double sum = 1.0;
    double term = 1.0;
    const double quarter = 0.25 * z * z;
    for (int k = 1; k < 40; ++k)
    {
        term *= quarter / (static_cast<double>(k) * static_cast<double>(k));
        sum += term;
        if (term < 1.0e-12 * sum) break;
    }
    return sum;
}

} // namespace

void MiPlaitsModule::prepare(double sampleRate, std::uint32_t) noexcept
{
    sampleRate_ = std::clamp(sampleRate, 8000.0, 384000.0);
    // Solo al decimar hay contenido que se plegaria dentro de la banda audible.
    antiAlias_ = sampleRate_ < kPlaitsRate;
    if (antiAlias_) buildResampleTable();
    reset();
}

void MiPlaitsModule::buildResampleTable() noexcept
{
    // Sinc enventanado (Kaiser) con el corte en el 90 % del Nyquist del host,
    // medido sobre la rate interna: lo que caeria plegado al decimar ya viene
    // atenuado, y a 44,1 kHz la perdida queda por encima de 19 kHz.
    const double fc = std::min(0.45, 0.45 * sampleRate_ / kPlaitsRate);
    constexpr double kBeta = 5.0;
    constexpr double kResamplePi = 3.14159265358979323846;
    const double windowNorm = 1.0 / besselI0(kBeta);
    for (int phase = 0; phase < kResamplePhases; ++phase)
    {
        const double frac = static_cast<double>(phase) / static_cast<double>(kResamplePhases);
        float* row = resampleTable_.data() + static_cast<std::size_t>(phase) * kResampleTaps;
        double sum = 0.0;
        for (int tap = 0; tap < kResampleTaps; ++tap)
        {
            const double t = frac - static_cast<double>(tap - (kResampleHalf - 1));
            const double arg = 2.0 * fc * t;
            const double sinc = std::fabs(arg) < 1.0e-9
                ? 1.0 : std::sin(kResamplePi * arg) / (kResamplePi * arg);
            const double r = t / static_cast<double>(kResampleHalf);
            const double window = std::fabs(r) >= 1.0
                ? 0.0 : besselI0(kBeta * std::sqrt(1.0 - r * r)) * windowNorm;
            const double h = 2.0 * fc * sinc * window;
            row[tap] = static_cast<float>(h);
            sum += h;
        }
        // Ganancia unitaria en continua para cada fase.
        const float scale = sum > 0.0 ? static_cast<float>(1.0 / sum) : 1.0f;
        for (int tap = 0; tap < kResampleTaps; ++tap) row[tap] *= scale;
    }
}

void MiPlaitsModule::reset() noexcept
{
    for (std::uint32_t v = 0; v < kVoices; ++v)
    {
        VoiceSlot& slot = voices_[v];
        slot.allocator.Init(arena_.data() + static_cast<std::size_t>(v) * kArenaBytes, kArenaBytes);
        slot.voice.Init(&slot.allocator);
        slot.previousGate = 0.0f;
        slot.produced = 0;
        // El interpolador lee unas muestras por detras del indice actual; el
        // ring se limpia para que ese arranque no recicle audio de antes.
        for (std::uint32_t frame = 0; frame < kRingFrames; ++frame)
        {
            slot.out[frame] = 0.0f;
            slot.aux[frame] = 0.0f;
        }
    }
    sourcePosition_ = 0.0;
    produced_ = 0;
}

void MiPlaitsModule::setParam(spec::ParamId param, float value) noexcept
{
    switch (param)
    {
        case spec::ParamId::mi_plaits_model: model_ = std::clamp(value, 0.0f, static_cast<float>(kModels - 1)); break;
        case spec::ParamId::mi_plaits_harmonics: harmonics_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_plaits_timbre: timbre_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_plaits_morph: morph_ = std::clamp(value, 0.0f, 127.0f); break;
        case spec::ParamId::mi_plaits_lpg_decay: lpgDecay_ = std::clamp(value, 0.0f, 127.0f); break;
        // `voices` (1-16, 16 por defecto) es el limite de polifonia del parche;
        // recorta cuantas voces se procesan sin cambiar lo que hace cada voz.
        case spec::ParamId::mi_plaits_voices:
            setPolyphonyLimit(static_cast<std::uint32_t>(
                std::clamp(static_cast<int>(std::lround(value)), 1, static_cast<int>(kVoices))));
            break;
        default: break;
    }
}

void MiPlaitsModule::process(const ProcessContext& ctx, const PortBus* inputs, PortBus* outputs) noexcept
{
    if (outputs == nullptr) return;
    const std::uint32_t n = blockSamples(ctx);
    // El limite recorta las voces pedidas; cada voz restante suena igual, de modo
    // que en monofonia la salida es identica con cualquier limite. El techo por
    // modelo se aplica al final, asi que el parametro `voices` del parche no
    // puede pedir mas voces de las que el motor caro aprovecha.
    const int model = std::clamp(static_cast<int>(std::lround(model_)), 0, static_cast<int>(kModels) - 1);
    const std::uint32_t channels = std::max<std::uint32_t>(1, std::min(
        std::min(polyVoiceCount(inputs, 5), polyphonyLimit_),
        modelVoiceCeiling(static_cast<std::uint32_t>(model))));
    setOutputChannels(outputs, 2, channels);
    if (n == 0) return;

    const double step = kPlaitsRate / sampleRate_;
    const double start = sourcePosition_;
    const int lastSample = static_cast<int>(n) - 1;
    // Con sinc hacen falta kResampleHalf muestras por delante del indice i0;
    // con interpolacion lineal, una.
    const bool antiAlias = antiAlias_;
    const int lookahead = antiAlias ? kResampleHalf : 1;

    // El firmware usa el decay del LPG de 50 ms (0) a un golpe seco (1); el
    // control del modulo mantiene su sentido: 0 corto, 127 largo.
    const float decay = 1.0f - lpgDecay_ * (1.0f / 127.0f);

    for (std::uint32_t voice = 0; voice < channels; ++voice)
    {
        VoiceSlot& slot = voices_[voice];

        // Una voz que no sono en bloques anteriores se pone al dia para que su
        // motor y su ring compartan la misma linea temporal.
        while (slot.produced < produced_)
        {
            const int chunk = std::min<int>(static_cast<int>(plaits::kBlockSize), produced_ - slot.produced);
            const int hostIndex = 0;
            plaits::Patch patch{};
            patch.note = 60.0f + readInput(inputs, 0, voice, hostIndex) * 12.0f;
            patch.harmonics = std::clamp((harmonics_ + readInput(inputs, 4, voice, hostIndex) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
            patch.timbre = std::clamp((timbre_ + readInput(inputs, 2, voice, hostIndex) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
            patch.morph = std::clamp((morph_ + readInput(inputs, 3, voice, hostIndex) * 127.0f) * (1.0f / 127.0f), 0.0f, 1.0f);
            patch.engine = model;
            patch.decay = decay;
            patch.lpg_colour = 0.5f;
            plaits::Modulations mods{};
            mods.level_patched = true;
            mods.trigger_patched = true;
            plaits::Voice::Frame frames[plaits::kMaxBlockSize]{};
            slot.voice.Render(patch, mods, frames, static_cast<std::size_t>(chunk));
            for (int i = 0; i < chunk; ++i)
            {
                slot.out[(slot.produced + i) % kRingFrames] = static_cast<float>(frames[i].out) * (1.0f / 32768.0f);
                slot.aux[(slot.produced + i) % kRingFrames] = static_cast<float>(frames[i].aux) * (1.0f / 32768.0f);
            }
            slot.produced += chunk;
        }

        for (std::uint32_t i = 0; i < n; ++i)
        {
            const double x = start + static_cast<double>(i) * step;
            const int i0 = static_cast<int>(std::floor(x));

            // Renderiza solo las tramas internas que aun no existen, sin perder
            // las de sobra: el motor avanza justo lo que se consume.
            while (slot.produced <= i0 + lookahead)
            {
                const int hostIndex = std::clamp(
                    static_cast<int>(std::floor((static_cast<double>(slot.produced) - start) / step)),
                    0, lastSample);
                const float gate = readInput(inputs, 1, voice, static_cast<std::uint32_t>(hostIndex)) > 0.5f ? 1.0f : 0.0f;
                slot.previousGate = gate;

                plaits::Patch patch{};
                patch.note = 60.0f + readInput(inputs, 0, voice, static_cast<std::uint32_t>(hostIndex)) * 12.0f;
                patch.harmonics = std::clamp(
                    (harmonics_ + readInput(inputs, 4, voice, static_cast<std::uint32_t>(hostIndex)) * 127.0f) * (1.0f / 127.0f),
                    0.0f, 1.0f);
                patch.timbre = std::clamp(
                    (timbre_ + readInput(inputs, 2, voice, static_cast<std::uint32_t>(hostIndex)) * 127.0f) * (1.0f / 127.0f),
                    0.0f, 1.0f);
                patch.morph = std::clamp(
                    (morph_ + readInput(inputs, 3, voice, static_cast<std::uint32_t>(hostIndex)) * 127.0f) * (1.0f / 127.0f),
                    0.0f, 1.0f);
                patch.frequency_modulation_amount = 0.0f;
                patch.timbre_modulation_amount = 0.0f;
                patch.morph_modulation_amount = 0.0f;
                patch.engine = model;
                patch.decay = decay;
                patch.lpg_colour = 0.5f;

                plaits::Modulations mods{};
                mods.level = gate;
                mods.trigger = gate; // la puerta completa: Voice detecta el flanco
                mods.trigger_patched = true;
                mods.level_patched = true;

                const int room = static_cast<int>(kRingFrames) - (lookahead + 1) - (slot.produced - i0);
                const int chunk = std::clamp(std::min<int>(static_cast<int>(plaits::kBlockSize), room), 1, static_cast<int>(plaits::kMaxBlockSize));
                plaits::Voice::Frame frames[plaits::kMaxBlockSize]{};
                slot.voice.Render(patch, mods, frames, static_cast<std::size_t>(chunk));
                for (int k = 0; k < chunk; ++k)
                {
                    slot.out[(slot.produced + k) % kRingFrames] = static_cast<float>(frames[k].out) * (1.0f / 32768.0f);
                    slot.aux[(slot.produced + k) % kRingFrames] = static_cast<float>(frames[k].aux) * (1.0f / 32768.0f);
                }
                slot.produced += chunk;
            }

            const float frac = static_cast<float>(x - static_cast<double>(i0));
            if (antiAlias)
            {
                int phase = static_cast<int>(frac * static_cast<float>(kResamplePhases));
                if (phase >= kResamplePhases) phase = kResamplePhases - 1;
                const float* row = resampleTable_.data()
                    + static_cast<std::size_t>(phase) * kResampleTaps;
                const int base = i0 - (kResampleHalf - 1);
                float left = 0.0f;
                float right = 0.0f;
                for (int tap = 0; tap < kResampleTaps; ++tap)
                {
                    const int index = (base + tap + static_cast<int>(kRingFrames))
                        & (static_cast<int>(kRingFrames) - 1);
                    left += slot.out[index] * row[tap];
                    right += slot.aux[index] * row[tap];
                }
                outputs[0].data[voice][i] = left;
                outputs[1].data[voice][i] = right;
            }
            else
            {
                const float a0 = slot.out[i0 % kRingFrames];
                const float b0 = slot.out[(i0 + 1) % kRingFrames];
                const float a1 = slot.aux[i0 % kRingFrames];
                const float b1 = slot.aux[(i0 + 1) % kRingFrames];
                outputs[0].data[voice][i] = a0 + (b0 - a0) * frac;
                outputs[1].data[voice][i] = a1 + (b1 - a1) * frac;
            }
        }
    }

    sourcePosition_ = start + static_cast<double>(n) * step;
    produced_ = voices_[0].produced;
}

// ---------------------------------------------------------------- mi_marbles ---

} // namespace abd::axmod::dsp
