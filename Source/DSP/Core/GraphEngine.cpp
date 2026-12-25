#include "Core/GraphEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

namespace abd::axmod::dsp {

namespace {
inline constexpr double kTwoPi = 6.28318530717958647692;
} // namespace

GraphEngine::~GraphEngine()
{
    retired_.clear();
    delete activeGraph_.exchange(nullptr, std::memory_order_acq_rel);
}

void GraphEngine::prepare(double sampleRate, std::uint32_t maxBlockSize) noexcept
{
    sampleRate_ = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    maxBlockSize_ = std::max<std::uint32_t>(1, maxBlockSize);

    const double coeff = 1.0 - (kTwoPi * 5.0 / sampleRate_);
    dcR_ = static_cast<float>(std::clamp(coeff, 0.9, 0.99995));
    for (auto& limiter : limiters_)
    {
        limiter.prepare(sampleRate_);
        limiter.setCeilingDb(-0.2f);
    }
    reset();

    if (auto* g = activeGraph_.load(std::memory_order_acquire))
    {
        g->prepare(sampleRate_, static_cast<std::uint32_t>(kSubBlockSize));
    }
}

void GraphEngine::reset() noexcept
{
    dcStates_ = {};
    for (auto& limiter : limiters_) limiter.reset();
    if (auto* g = activeGraph_.load(std::memory_order_acquire))
    {
        g->reset();
    }
}

void GraphEngine::publishGraph(std::unique_ptr<CompiledGraph> nextGraph)
{
    if (nextGraph)
    {
        nextGraph->prepare(sampleRate_, static_cast<std::uint32_t>(kSubBlockSize));
    }
    const std::uint64_t epochSnapshot = audioEpoch_.load(std::memory_order_acquire);
    CompiledGraph* rawNext = nextGraph.release();
    CompiledGraph* prev = activeGraph_.exchange(rawNext, std::memory_order_acq_rel);
    if (prev != nullptr)
    {
        retired_.push_back(RetiredGraph{std::unique_ptr<CompiledGraph>(prev), epochSnapshot});
    }
    reclaimRetired();
}

std::size_t GraphEngine::reclaimRetired()
{
    const std::uint64_t currentEpoch = audioEpoch_.load(std::memory_order_acquire);
    const bool audioActive = inAudioBlock_.load(std::memory_order_acquire);
    std::size_t reclaimed = 0;

    auto it = retired_.begin();
    while (it != retired_.end())
    {
        if (!audioActive || currentEpoch > it->retiredAtEpoch)
        {
            it = retired_.erase(it);
            ++reclaimed;
        }
        else
        {
            ++it;
        }
    }
    return reclaimed;
}

void GraphEngine::setLimiterEnabled(bool enabled) noexcept
{
    for (auto& limiter : limiters_) limiter.setEnabled(enabled);
}

void GraphEngine::dispatchMidiEvent(const MidiEvent& event) noexcept
{
    if (auto* graph = activeGraph_.load(std::memory_order_acquire))
        graph->dispatchMidi(event);
}

bool GraphEngine::pushParamChange(std::uint32_t instanceKey, spec::ParamId param, float value) noexcept
{
    const std::size_t w = paramWriteIdx_.load(std::memory_order_relaxed);
    const std::size_t r = paramReadIdx_.load(std::memory_order_acquire);
    if ((w - r) >= kParamQueueCap) return false;

    paramQueue_[w & kParamQueueMask] = ParamEvent{instanceKey, param, value};
    paramWriteIdx_.store(w + 1, std::memory_order_release);
    return true;
}

void GraphEngine::setTransport(double bpm, bool playing) noexcept
{
    bpm_.store(std::clamp(bpm, 20.0, 400.0), std::memory_order_relaxed);
    transportPlaying_.store(playing, std::memory_order_relaxed);
}

void GraphEngine::drainParamQueue(CompiledGraph* graph) noexcept
{
    std::size_t r = paramReadIdx_.load(std::memory_order_relaxed);
    const std::size_t w = paramWriteIdx_.load(std::memory_order_acquire);
    while (r != w)
    {
        const ParamEvent& ev = paramQueue_[r & kParamQueueMask];
        if (graph != nullptr)
        {
            graph->setParam(ev.instanceKey, ev.param, ev.value);
        }
        ++r;
    }
    paramReadIdx_.store(r, std::memory_order_release);
}

} // namespace abd::axmod::dsp
