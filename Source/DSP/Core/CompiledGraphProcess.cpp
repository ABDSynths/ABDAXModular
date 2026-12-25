#include "Core/CompiledGraph.h"
#include "Modules/KsolotiModules.h"
#include "Modules/Wave1Modules.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace abd::axmod::dsp {

void CompiledGraph::prepare(double sampleRate, std::uint32_t maxSubBlock) noexcept
{
    for (auto& node : nodes_)
    {
        if (node.module) node.module->prepare(sampleRate, maxSubBlock);
    }
    reset();
}

void CompiledGraph::reset() noexcept
{
    for (auto& b : inBuses_) b.clear();
    for (auto& b : outBuses_) b.clear();
    for (auto& b : prevOutBuses_) b.clear();
    for (auto& node : nodes_)
    {
        if (node.module) node.module->reset();
    }
}

bool CompiledGraph::setParam(std::uint32_t instanceKey, spec::ParamId param, float value) noexcept
{
    for (const auto& node : nodes_)
    {
        if (node.instanceKey == instanceKey && node.module)
        {
            node.module->setParam(param, value);
            return true;
        }
    }
    return false;
}

void CompiledGraph::dispatchMidi(const MidiEvent& event) noexcept
{
    for (auto& route : midiRoutes_)
    {
        if (route.midi == nullptr) continue;
        if (event.portHash != 0 && route.portHash != 0 && event.portHash != route.portHash) continue;
        if (event.channel != 0 && route.channel != 0 && event.channel != route.channel) continue;

        switch (event.kind)
        {
            case MidiEvent::Kind::noteOn:
                route.midi->noteOn(event.note, event.value);
                break;
            case MidiEvent::Kind::noteOff:
                route.midi->noteOff(event.note);
                break;
            case MidiEvent::Kind::allNotesOff:
                route.midi->reset();
                break;
            case MidiEvent::Kind::pitchBend:
                route.midi->setPitchBend(event.value);
                break;
            case MidiEvent::Kind::modWheel:
                route.midi->setModWheel(event.value);
                break;
            case MidiEvent::Kind::controlChange:
                if (event.controller == 1) route.midi->setModWheel(event.value);
                else if (event.controller == 120 || event.controller == 123) route.midi->reset();
                break;
        }
    }
}

void CompiledGraph::processSubBlock(const ProcessContext& ctx,
                                    const float* extInL,
                                    const float* extInR,
                                    float* outL,
                                    float* outR) noexcept
{
    const float* inputs[2] {extInL, extInR};
    float* outputs[2] {outL, outR};
    processSubBlock(ctx, AudioIoView{inputs, (extInL != nullptr && extInR != nullptr) ? 2u : 0u, outputs, 2u});
}

void CompiledGraph::resetCpuAccumulators() noexcept
{
    std::fill(nodeCpuNs_.begin(), nodeCpuNs_.end(), 0.0f);
}

void CompiledGraph::setSignalProbeTarget(std::uint32_t instanceKey, std::uint16_t portIndex, bool input) noexcept
{
    if (instanceKey == 0)
    {
        clearTarget();
        return;
    }
    probeActive_.store(false, std::memory_order_relaxed);
    probeInstanceKey_.store(instanceKey, std::memory_order_relaxed);
    probePortIndex_.store(portIndex, std::memory_order_relaxed);
    probeInput_.store(input, std::memory_order_relaxed);
    probeValue_.store(0.0f, std::memory_order_relaxed);
    probePeak_.store(0.0f, std::memory_order_relaxed);
    probeChannels_.store(1u, std::memory_order_relaxed);
    probeValid_.store(false, std::memory_order_relaxed);
    probeActive_.store(true, std::memory_order_release);
}

void CompiledGraph::clearTarget() noexcept
{
    probeActive_.store(false, std::memory_order_release);
    probeValid_.store(false, std::memory_order_relaxed);
    probeValue_.store(0.0f, std::memory_order_relaxed);
    probePeak_.store(0.0f, std::memory_order_relaxed);
    probeChannels_.store(1u, std::memory_order_relaxed);
}

SignalProbeSnapshot CompiledGraph::readSignalProbe() const noexcept
{
    if (!probeActive_.load(std::memory_order_acquire)) return {};
    return SignalProbeSnapshot{
        probeValue_.load(std::memory_order_relaxed),
        probePeak_.load(std::memory_order_relaxed),
        std::clamp(probeChannels_.load(std::memory_order_relaxed), 1u, static_cast<std::uint32_t>(kMaxPolyVoices)),
        probeValid_.load(std::memory_order_acquire),
    };
}

void CompiledGraph::updateSignalProbe() noexcept
{
    if (!probeActive_.load(std::memory_order_relaxed)) return;

    float value = 0.0f;
    float peak = 0.0f;
    std::uint32_t channels = 1u;
    bool valid = false;
    const std::uint32_t instanceKey = probeInstanceKey_.load(std::memory_order_relaxed);
    const std::uint16_t portIndex = probePortIndex_.load(std::memory_order_relaxed);
    const bool input = probeInput_.load(std::memory_order_relaxed);

    for (const auto& node : nodes_)
    {
        if (node.instanceKey != instanceKey) continue;
        const std::uint16_t portLimit = input ? node.allocInputs : node.allocOutputs;
        if (portIndex >= portLimit) break;

        const auto& bus = input ? inBuses_[node.inOffset + portIndex] : outBuses_[node.outOffset + portIndex];
        channels = std::clamp(bus.activeChannels, 1u, static_cast<std::uint32_t>(kMaxPolyVoices));
        value = PortBus::sanitizeSample(bus.data[0][0]);
        for (std::uint32_t channel = 0; channel < channels; ++channel)
        {
            for (std::size_t sample = 0; sample < kSubBlockSize; ++sample)
            {
                const float x = PortBus::sanitizeSample(bus.data[channel][sample]);
                peak = std::max(peak, std::fabs(x));
            }
        }
        valid = true;
        break;
    }

    probeValue_.store(value, std::memory_order_relaxed);
    probePeak_.store(peak, std::memory_order_relaxed);
    probeChannels_.store(channels, std::memory_order_relaxed);
    probeValid_.store(valid, std::memory_order_release);
}

void CompiledGraph::processSubBlock(const ProcessContext& ctx, const AudioIoView& audio) noexcept
{
    processSubBlock(ctx, audio, false);
}

void CompiledGraph::processSubBlock(const ProcessContext& ctx, const AudioIoView& audio, bool measureCpu) noexcept
{
    const std::size_t nSamples = std::min<std::size_t>(ctx.numSamples, kSubBlockSize);
    const std::uint32_t numIn = std::min<std::uint32_t>(audio.numInputs, kMaxAudioChannels);
    const std::uint32_t numOut = std::min<std::uint32_t>(audio.numOutputs, kMaxAudioChannels);

    for (std::uint32_t ch = 0; ch < numOut; ++ch)
    {
        if (audio.outputs != nullptr && audio.outputs[ch] != nullptr)
            std::memset(audio.outputs[ch], 0, nSamples * sizeof(float));
    }

    for (std::size_t nodeIdx = 0; nodeIdx < nodes_.size(); ++nodeIdx)
    {
        const auto& node = nodes_[nodeIdx];
        for (std::uint16_t p = 0; p < node.allocInputs; ++p)
        {
            inBuses_[node.inOffset + p].clear();
            inBuses_[node.inOffset + p].activeChannels = 0;
        }
        if (node.isAudioIn && node.allocInputs >= 8 && audio.inputs != nullptr)
        {
            for (std::uint32_t ch = 0; ch < 8 && ch < numIn; ++ch)
            {
                if (audio.inputs[ch] != nullptr)
                    std::memcpy(inBuses_[node.inOffset + ch].data[0], audio.inputs[ch], nSamples * sizeof(float));
            }
        }
        else if (node.isAudioIn && node.allocInputs >= 2 && audio.inputs != nullptr)
        {
            const std::uint32_t chL = node.audioInL;
            const std::uint32_t chR = node.audioInR;
            if (chL < numIn && chR < numIn && audio.inputs[chL] != nullptr && audio.inputs[chR] != nullptr)
            {
                std::memcpy(inBuses_[node.inOffset].data[0], audio.inputs[chL], nSamples * sizeof(float));
                std::memcpy(inBuses_[node.inOffset + 1].data[0], audio.inputs[chR], nSamples * sizeof(float));
            }
        }
        for (std::uint32_t wi = node.wireStart; wi < node.wireEnd; ++wi)
        {
            const WireOp& w = wires_[wi];
            const PortBus& src = w.isFeedback ? prevOutBuses_[w.srcOutBus] : outBuses_[w.srcOutBus];
            inBuses_[w.dstInBus].copyFrom(src);
        }
        if (node.bypassed)
        {
            for (std::uint16_t p = 0; p < node.allocOutputs; ++p)
            {
                if (p < node.allocInputs)
                    outBuses_[node.outOffset + p].copyFrom(inBuses_[node.inOffset + p]);
                else if (node.allocInputs == 1)
                    outBuses_[node.outOffset + p].copyFrom(inBuses_[node.inOffset]);
                else
                    outBuses_[node.outOffset + p].clear();
            }
        }
        else if (node.module)
        {
            const PortBus* inPtr = node.allocInputs > 0 ? &inBuses_[node.inOffset] : nullptr;
            PortBus* outPtr = node.allocOutputs > 0 ? &outBuses_[node.outOffset] : nullptr;
            if (measureCpu && nodeIdx < nodeCpuNs_.size())
            {
                const auto t0 = std::chrono::steady_clock::now();
                node.module->process(ctx, inPtr, outPtr);
                const auto dt = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - t0).count();
                nodeCpuNs_[nodeIdx] += static_cast<float>(dt > 0 ? dt : 0);
            }
            else
            {
                node.module->process(ctx, inPtr, outPtr);
            }
        }
    }

    if (feedbackWires_ > 0 && !outBuses_.empty())
    {
        std::memcpy(prevOutBuses_.data(), outBuses_.data(), outBuses_.size() * sizeof(PortBus));
    }

    updateSignalProbe();

    if (audio.outputs == nullptr || numOut == 0) return;
    for (const auto& outNode : nodes_)
    {
        if (!outNode.isAudioOut || outNode.allocOutputs < 2) continue;
        if (outNode.allocOutputs >= 8)
        {
            for (std::uint32_t ch = 0; ch < 8; ++ch)
            {
                const std::uint32_t dstCh = ch < numOut ? ch : (ch % numOut);
                if (audio.outputs[dstCh] == nullptr) continue;
                const float* src = outBuses_[outNode.outOffset + ch].data[0];
                if (ch < numOut)
                {
                    std::memcpy(audio.outputs[dstCh], src, nSamples * sizeof(float));
                }
                else
                {
                    for (std::uint32_t i = 0; i < nSamples; ++i)
                        audio.outputs[dstCh][i] += src[i];
                }
            }
            continue;
        }
        const std::uint32_t chL = outNode.audioOutL;
        const std::uint32_t chR = outNode.audioOutR;
        if (chL >= numOut || chR >= numOut) continue;
        if (audio.outputs[chL] != nullptr)
            std::memcpy(audio.outputs[chL], outBuses_[outNode.outOffset].data[0], nSamples * sizeof(float));
        if (audio.outputs[chR] != nullptr && chR != chL)
            std::memcpy(audio.outputs[chR], outBuses_[outNode.outOffset + 1].data[0], nSamples * sizeof(float));
    }
}

} // namespace abd::axmod::dsp
