#include "Core/AbdmWasmBridge.h"
#include "Core/AbdmWasmBridgeState.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <type_traits>

namespace {
using namespace abd::axmod;
using namespace abd::axmod::dsp;
using abd::axmod::wasm_detail::bridgeState;
} // namespace

extern "C" {

int abdm_read_scope(float* dst, int maxSamples) noexcept
{
    if (maxSamples <= 0 || dst == nullptr) return 0;
    return static_cast<int>(bridgeState().session.readScope(dst, static_cast<std::size_t>(maxSamples)));
}

float abdm_get_peak_rms() noexcept
{
    return bridgeState().session.peakRms();
}

void abdm_set_cpu_meter_enabled(int enabled) noexcept
{
    bridgeState().session.setCpuMeterEnabled(enabled != 0);
}

float abdm_get_total_cpu_pct() noexcept
{
    return bridgeState().session.totalCpuPct();
}

int abdm_read_node_cpu(std::uint32_t* dstKeys, float* dstPct, int maxNodes) noexcept
{
    if (dstKeys == nullptr || dstPct == nullptr || maxNodes <= 0) return 0;
    return static_cast<int>(bridgeState().session.readNodeCpu(dstKeys, dstPct, static_cast<std::size_t>(maxNodes)));
}

void abdm_set_signal_probe_target(std::uint32_t instanceKey, std::uint16_t portIndex, int input) noexcept
{
    bridgeState().session.setSignalProbeTarget(instanceKey, portIndex, input != 0);
}

void abdm_clear_target() noexcept
{
    bridgeState().session.clearTarget();
}

int abdm_read_signal_probe(float* value, float* peak, int* activeChannels) noexcept
{
    if (value == nullptr || peak == nullptr || activeChannels == nullptr) return 0;
    const auto snapshot = bridgeState().session.readSignalProbe();
    *value = snapshot.value;
    *peak = snapshot.peak;
    *activeChannels = std::clamp(static_cast<int>(snapshot.activeChannels), 1, static_cast<int>(kMaxPolyVoices));
    return snapshot.valid ? 1 : 0;
}

int abdm_read_tuner(float* outFreqHz, float* outCents, int* outMidiNote) noexcept
{
    float f = 0.0f, c = 0.0f;
    std::int32_t m = -1;
    const bool ok = bridgeState().session.readTunerTelemetry(f, c, m);
    if (outFreqHz != nullptr) *outFreqHz = f;
    if (outCents != nullptr) *outCents = c;
    if (outMidiNote != nullptr) *outMidiNote = static_cast<int>(m);
    return ok ? 1 : 0;
}

int abdm_read_cv_meter(float* outCurrentV, float* outMinV, float* outMaxV, float* outPeakToPeakV, int* outMode) noexcept
{
    float cur = 0.0f, mn = 0.0f, mx = 0.0f, pp = 0.0f;
    std::int32_t mode = 0;
    const bool ok = bridgeState().session.readCvMeterTelemetry(cur, mn, mx, pp, mode);
    if (outCurrentV != nullptr) *outCurrentV = cur;
    if (outMinV != nullptr) *outMinV = mn;
    if (outMaxV != nullptr) *outMaxV = mx;
    if (outPeakToPeakV != nullptr) *outPeakToPeakV = pp;
    if (outMode != nullptr) *outMode = static_cast<int>(mode);
    return ok ? 1 : 0;
}

int abdm_set_module_tuning(std::uint32_t instanceKey, const float* table128, int count) noexcept
{
    return bridgeState().session.setModuleTuning(
               instanceKey, table128, count > 0 ? static_cast<std::size_t>(count) : 0)
        ? 1
        : 0;
}

int abdm_read_dual_scope(float* dstA, float* dstB, int maxSamples, int* outMode, float* outGain) noexcept
{
    int mode = 0;
    float gain = 1.0f;
    const std::size_t n = bridgeState().session.readDualScope(
        dstA, dstB, maxSamples > 0 ? static_cast<std::size_t>(maxSamples) : 0, mode, gain);
    if (outMode != nullptr) *outMode = mode;
    if (outGain != nullptr) *outGain = gain;
    return static_cast<int>(n);
}

int abdm_read_fft_samples(float* dst, int maxSamples, float* outGain) noexcept
{
    float gain = 1.0f;
    const std::size_t n = bridgeState().session.readFftSamples(
        dst, maxSamples > 0 ? static_cast<std::size_t>(maxSamples) : 0, gain);
    if (outGain != nullptr) *outGain = gain;
    return static_cast<int>(n);
}

int abdm_set_module_sample(std::uint32_t instanceKey,
                           const float* left,
                           const float* right,
                           int numFrames,
                           double sampleRate) noexcept
{
    if (instanceKey == 0 || left == nullptr || numFrames <= 0) return 0;
    return bridgeState().session.setModuleSample(
               instanceKey, left, right, static_cast<std::size_t>(numFrames), sampleRate)
        ? 1
        : 0;
}

int abdm_drain_midi_out(std::uint8_t* dst, int maxEvents) noexcept
{
    if (dst == nullptr || maxEvents <= 0) return 0;

    struct WireEvent
    {
        std::uint8_t kind;
        std::uint8_t channel;
        std::uint16_t pad0;
        std::int32_t note;
        std::int32_t controller;
        float value;
        std::uint64_t portHash;
        std::uint32_t sourceKey;
        std::uint32_t pad1;
    };
    static_assert(sizeof(WireEvent) == 32, "MIDI out wire event must stay 32 bytes");
    static_assert(std::is_trivially_copyable_v<WireEvent>, "MIDI out wire event must be trivially copyable");

    std::array<MidiEvent, 64> events{};
    const std::size_t requested = std::min<std::size_t>(static_cast<std::size_t>(maxEvents), events.size());
    const std::size_t count = bridgeState().session.drainMidiOut(events.data(), requested);
    for (std::size_t i = 0; i < count; ++i)
    {
        const auto& ev = events[i];
        const WireEvent wire{
            static_cast<std::uint8_t>(ev.kind),
            static_cast<std::uint8_t>(std::min<std::uint16_t>(ev.channel, 16)),
            0,
            ev.note,
            ev.controller,
            ev.value,
            ev.portHash,
            ev.sourceKey,
            0};
        std::memcpy(dst + i * sizeof(WireEvent), &wire, sizeof(WireEvent));
    }
    return static_cast<int>(count);
}

} // extern "C"
