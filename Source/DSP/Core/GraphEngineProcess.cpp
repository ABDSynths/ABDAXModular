#include "Core/GraphEngine.h"

#include <algorithm>
#include <chrono>
#include <cstring>

namespace abd::axmod::dsp {

void GraphEngine::applyDcBlocker(float* buf, std::uint32_t numFrames, DcBlockerState& state) noexcept
{
    for (std::uint32_t i = 0; i < numFrames; ++i)
    {
        const float x = PortBus::sanitizeSample(buf[i]);
        const float y = x - state.xPrev + dcR_ * state.yPrev;
        state.xPrev = x;
        state.yPrev = PortBus::sanitizeSample(y);
        buf[i] = state.yPrev;
    }
}

void GraphEngine::processBlock(const float* inL,
                               const float* inR,
                               float* outL,
                               float* outR,
                               std::uint32_t numFrames) noexcept
{
    const float* inputs[2] {inL, inR};
    float* outputs[2] {outL, outR};
    processBlock(inputs, (inL != nullptr && inR != nullptr) ? 2u : 0u, outputs, 2u, numFrames);
}

void GraphEngine::processBlock(const float* const* inputs,
                               std::uint32_t numInputs,
                               float* const* outputs,
                               std::uint32_t numOutputs,
                               std::uint32_t numFrames) noexcept
{
    if (outputs == nullptr || numOutputs == 0 || numFrames == 0) return;

    const std::uint32_t nIn = std::min<std::uint32_t>(numInputs, kMaxAudioChannels);
    const std::uint32_t nOut = std::min<std::uint32_t>(numOutputs, kMaxAudioChannels);

    inAudioBlock_.store(true, std::memory_order_seq_cst);
    CompiledGraph* graph = activeGraph_.load(std::memory_order_acquire);
    drainParamQueue(graph);

    if (graph == nullptr)
    {
        for (std::uint32_t ch = 0; ch < nOut; ++ch)
        {
            if (outputs[ch] != nullptr)
                std::memset(outputs[ch], 0, static_cast<std::size_t>(numFrames) * sizeof(float));
        }
        audioEpoch_.fetch_add(1, std::memory_order_release);
        inAudioBlock_.store(false, std::memory_order_release);
        return;
    }

    const double bpm = bpm_.load(std::memory_order_relaxed);
    const bool playing = transportPlaying_.load(std::memory_order_relaxed);
    const bool measureCpu = cpuMeterEnabled_.load(std::memory_order_relaxed);
    const auto blockT0 = measureCpu ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
    if (measureCpu) graph->resetCpuAccumulators();

    std::array<std::array<float, kSubBlockSize>, kMaxAudioChannels> cleanInputs{};
    std::uint32_t offset = 0;
    while (offset < numFrames)
    {
        const std::uint32_t chunk = std::min<std::uint32_t>(static_cast<std::uint32_t>(kSubBlockSize), numFrames - offset);
        const float* cleanPtrs[kMaxAudioChannels] {};
        float* outPtrs[kMaxAudioChannels] {};

        for (std::uint32_t ch = 0; ch < nIn; ++ch)
        {
            if (inputs == nullptr || inputs[ch] == nullptr) continue;
            for (std::uint32_t i = 0; i < chunk; ++i)
                cleanInputs[ch][i] = PortBus::sanitizeSample(inputs[ch][offset + i]);
            cleanPtrs[ch] = cleanInputs[ch].data();
        }
        for (std::uint32_t ch = 0; ch < nOut; ++ch)
        {
            if (outputs[ch] != nullptr) outPtrs[ch] = outputs[ch] + offset;
        }

        const ProcessContext ctx{sampleRate_, chunk, bpm, playing, &midiOutQueue_};
        graph->processSubBlock(ctx, AudioIoView{cleanPtrs, nIn, outPtrs, nOut}, measureCpu);
        offset += chunk;
    }

    for (std::uint32_t ch = 0; ch < nOut; ++ch)
    {
        float* buffer = outputs[ch];
        if (buffer == nullptr) continue;
        if (dcBlockerEnabled_)
            applyDcBlocker(buffer, numFrames, dcStates_[ch]);
        else
        {
            for (std::uint32_t i = 0; i < numFrames; ++i)
                buffer[i] = PortBus::sanitizeSample(buffer[i]);
        }
    }

    for (std::size_t pair = 0; pair < limiters_.size(); ++pair)
    {
        const std::size_t chL = pair * 2;
        const std::size_t chR = chL + 1;
        if (chR >= nOut) break;
        if (outputs[chL] != nullptr && outputs[chR] != nullptr)
            limiters_[pair].process(outputs[chL], outputs[chR], static_cast<int>(numFrames));
    }

    if (measureCpu)
    {
        const auto blockDt = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now() - blockT0).count();
        const double budgetNs = (static_cast<double>(numFrames) / std::max(1000.0, sampleRate_)) * 1e9;
        const float rawTotal = static_cast<float>(std::min(999.9, (static_cast<double>(blockDt > 0 ? blockDt : 0) / budgetNs) * 100.0));
        const float prevTotal = totalCpuPct_.load(std::memory_order_relaxed);
        totalCpuPct_.store(prevTotal * 0.85f + rawTotal * 0.15f, std::memory_order_relaxed);

        const auto& keys = graph->executionOrderKeys();
        const auto& nodeNs = graph->nodeCpuNs();
        const std::size_t count = std::min({keys.size(), nodeNs.size(), kMaxCpuMeterNodes});
        for (std::size_t i = 0; i < count; ++i)
        {
            const float rawNode = static_cast<float>(std::min(999.9, (static_cast<double>(nodeNs[i]) / budgetNs) * 100.0));
            const std::uint32_t prevKey = cpuNodeKeys_[i].load(std::memory_order_relaxed);
            const float prevPct = (prevKey == keys[i]) ? cpuNodePct_[i].load(std::memory_order_relaxed) : rawNode;
            cpuNodeKeys_[i].store(keys[i], std::memory_order_relaxed);
            cpuNodePct_[i].store(prevPct * 0.85f + rawNode * 0.15f, std::memory_order_relaxed);
        }
        cpuNodeCount_.store(static_cast<std::uint32_t>(count), std::memory_order_release);
    }

    audioEpoch_.fetch_add(1, std::memory_order_release);
    inAudioBlock_.store(false, std::memory_order_release);
}

void GraphEngine::setCpuMeterEnabled(bool enabled) noexcept
{
    cpuMeterEnabled_.store(enabled, std::memory_order_relaxed);
    if (!enabled)
    {
        totalCpuPct_.store(0.0f, std::memory_order_relaxed);
        cpuNodeCount_.store(0, std::memory_order_release);
    }
}

std::size_t GraphEngine::readNodeCpu(std::uint32_t* dstKeys, float* dstPct, std::size_t maxCount) const noexcept
{
    if (dstKeys == nullptr || dstPct == nullptr || maxCount == 0) return 0;
    const std::size_t count = std::min<std::size_t>(
        static_cast<std::size_t>(cpuNodeCount_.load(std::memory_order_acquire)),
        std::min(maxCount, kMaxCpuMeterNodes));
    for (std::size_t i = 0; i < count; ++i)
    {
        dstKeys[i] = cpuNodeKeys_[i].load(std::memory_order_relaxed);
        dstPct[i] = cpuNodePct_[i].load(std::memory_order_relaxed);
    }
    return count;
}

void GraphEngine::setSignalProbeTarget(std::uint32_t instanceKey, std::uint16_t portIndex, bool input) noexcept
{
    if (auto* graph = activeGraph_.load(std::memory_order_acquire)) graph->setSignalProbeTarget(instanceKey, portIndex, input);
}

void GraphEngine::clearTarget() noexcept
{
    if (auto* graph = activeGraph_.load(std::memory_order_acquire)) graph->clearTarget();
}

bool GraphEngine::signalProbeActive() const noexcept
{
    if (auto* graph = activeGraph_.load(std::memory_order_acquire)) return graph->signalProbeActive();
    return false;
}

SignalProbeSnapshot GraphEngine::readSignalProbe() const noexcept
{
    if (auto* graph = activeGraph_.load(std::memory_order_acquire)) return graph->readSignalProbe();
    return {};
}

} // namespace abd::axmod::dsp
