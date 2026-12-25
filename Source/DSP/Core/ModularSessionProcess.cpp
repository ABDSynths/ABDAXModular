#include "Core/ModularSession.h"
#include "Modules/Wave2Modules.h"
#include "Modules/Wave31AnalysisModules.h"

#include <algorithm>
#include <cmath>

namespace abd::axmod::dsp {

namespace {
inline constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

void ModularSession::processBlock(const float* inL,
                                  const float* inR,
                                  float* outL,
                                  float* outR,
                                  std::uint32_t numFrames) noexcept
{
    const float* inputs[2] {inL, inR};
    float* outputs[2] {outL, outR};
    processBlock(inputs, (inL != nullptr && inR != nullptr) ? 2u : 0u, outputs, 2u, numFrames);
}

void ModularSession::processBlock(const float* const* inputs,
                                  std::uint32_t numInputs,
                                  float* const* outputs,
                                  std::uint32_t numOutputs,
                                  std::uint32_t numFrames) noexcept
{
    if (outputs == nullptr || numOutputs == 0 || numFrames == 0) return;

    drainControlEvents();
    engine_.processBlock(inputs, numInputs, outputs, numOutputs, numFrames);

    float* outL = outputs[0];
    float* outR = numOutputs > 1 ? outputs[1] : nullptr;
    if (outL == nullptr || outR == nullptr) return;

    if (diagnostic440_.load(std::memory_order_relaxed))
    {
        const double phaseInc = kTwoPi * 440.0 / std::max(1000.0, sampleRate_);
        for (std::uint32_t i = 0; i < numFrames; ++i)
        {
            const float tone = 0.125f * static_cast<float>(std::sin(diagPhase_));
            outL[i] = std::clamp(outL[i] + tone, -0.98f, 0.98f);
            outR[i] = std::clamp(outR[i] + tone, -0.98f, 0.98f);
            diagPhase_ += phaseInc;
            if (diagPhase_ >= kTwoPi) diagPhase_ -= kTwoPi;
        }
    }

    double sumSq = 0.0;
    for (std::uint32_t i = 0; i < numFrames; ++i)
    {
        const double l = static_cast<double>(outL[i]);
        const double r = static_cast<double>(outR[i]);
        sumSq += 0.5 * (l * l + r * r);
    }
    const float blockRms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(numFrames)));
    const float prevPeak = lastPeakRms_.load(std::memory_order_relaxed);
    lastPeakRms_.store(std::max(blockRms, prevPeak * 0.88f), std::memory_order_relaxed);
}

float ModularSession::peakRms() const noexcept
{
    float peak = lastPeakRms_.load(std::memory_order_relaxed);
    if (auto* scope = primaryScope_.load(std::memory_order_acquire))
    {
        peak = std::max(peak, scope->peakRms());
    }
    return peak;
}

std::size_t ModularSession::readScope(float* dst, std::size_t maxSamples) const noexcept
{
    if (dst == nullptr || maxSamples == 0) return 0;
    if (auto* scope = primaryScope_.load(std::memory_order_acquire))
    {
        return scope->readScope(dst, maxSamples);
    }
    return 0;
}

bool ModularSession::readTunerTelemetry(float& freqHz, float& cents, std::int32_t& midiNote) const noexcept
{
    if (auto* tuner = primaryTuner_.load(std::memory_order_acquire))
    {
        const auto t = tuner->readTelemetry();
        freqHz = t.freqHz;
        cents = t.cents;
        midiNote = t.midiNote;
        return t.active;
    }
    return false;
}

bool ModularSession::readCvMeterTelemetry(float& currentV, float& minV, float& maxV, float& peakToPeakV, std::int32_t& mode) const noexcept
{
    if (auto* meter = primaryCvMeter_.load(std::memory_order_acquire))
    {
        const auto t = meter->readTelemetry();
        currentV = t.currentV;
        minV = t.minV;
        maxV = t.maxV;
        peakToPeakV = t.peakToPeakV;
        mode = t.mode;
        return true;
    }
    return false;
}

std::size_t ModularSession::readDualScope(float* dstA, float* dstB, std::size_t maxSamples, int& outMode, float& outGain) const noexcept
{
    if (auto* ds = primaryDualScope_.load(std::memory_order_acquire))
        return ds->readDualScope(dstA, dstB, maxSamples, outMode, outGain);
    return 0;
}

std::size_t ModularSession::readFftSamples(float* dst, std::size_t maxSamples, float& outGain) const noexcept
{
    if (auto* fft = primaryFft_.load(std::memory_order_acquire))
        return fft->readFftSamples(dst, maxSamples, outGain);
    return 0;
}

} // namespace abd::axmod::dsp
