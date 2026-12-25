#include "Core/ModularSession.h"
#include "Modules/FxRackIoModule.h"
#include "Modules/Wave2Modules.h"
#include "Modules/Wave31AnalysisModules.h"

#include <string>
#include <string_view>

namespace abd::axmod::dsp {

namespace {

std::string compactJson(std::string_view text)
{
    std::string out;
    out.reserve(text.size());
    bool inString = false;
    bool escaped = false;
    for (const char c : text)
    {
        if (inString)
        {
            out.push_back(c);
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') { inString = true; out.push_back(c); continue; }
        if (c != ' ' && c != '\t' && c != '\n' && c != '\r') out.push_back(c);
    }
    return out;
}

const std::string& defaultFxRackChassisJson()
{
    static const std::string json = [] {
        std::string s = "{\"topology\":3,\"slotCount\":8,\"limiterEnabled\":true,\"limiterCeilingDb\":-0.2,\"slots\":[";
        for (int i = 0; i < 8; ++i)
        {
            if (i > 0) s += ',';
            s += "{\"idx\":" + std::to_string(i) + ",\"engine\":0,\"algoId\":\"bypass\",\"name\":\"\",\"bypass\":0,\"duck\":0,\"duckAmt\":0.6,\"chain\":-1,\"mix\":1,\"p1\":0.5,\"p2\":0.5,\"p3\":0.5,\"p4\":0.8,\"p5\":0.5,\"p6\":0.5,\"p7\":0.5,\"p8\":0.5,\"p9\":0.5,\"p10\":0.5,\"p11\":0.5,\"p12\":0.5,\"mode\":0,\"preset\":0}";
        }
        s += "]}";
        return s;
    }();
    return json;
}

} // namespace

bool ModularSession::setFxRackChassis(std::uint32_t ownerInstanceKey, std::string_view chassisJson) noexcept
{
    try
    {
        std::string compact = compactJson(chassisJson);
        if (ownerInstanceKey == 0 || compact.empty())
        {
            clearFxRackChassis();
            return false;
        }
        const auto ownerIt = liveInstances_.find(ownerInstanceKey);
        auto* ownerFx = ownerIt != liveInstances_.end() ? dynamic_cast<FxRackIoModule*>(ownerIt->second.get()) : nullptr;
        if (ownerFx == nullptr)
        {
            clearFxRackChassis();
            return false;
        }
        if (fxRackOwnerKey_ != 0 && fxRackOwnerKey_ != ownerInstanceKey)
        {
            const auto oldIt = liveInstances_.find(fxRackOwnerKey_);
            if (oldIt != liveInstances_.end())
            {
                if (auto* oldFx = dynamic_cast<FxRackIoModule*>(oldIt->second.get()))
                {
                    oldFx->reset();
                    oldFx->chassis().fromJsonString(defaultFxRackChassisJson());
                }
            }
            fxRackOwnerKey_ = 0;
            fxRackChassisJson_.clear();
        }
        if (fxRackOwnerKey_ == ownerInstanceKey && fxRackChassisJson_ == compact)
            return true;
        ownerFx->reset();
        ownerFx->chassis().fromJsonString(defaultFxRackChassisJson());
        if (!ownerFx->chassis().fromJsonString(compact))
        {
            fxRackOwnerKey_ = ownerInstanceKey;
            fxRackChassisJson_.clear();
            return false;
        }
        fxRackOwnerKey_ = ownerInstanceKey;
        fxRackChassisJson_ = std::move(compact);
        return true;
    }
    catch (...)
    {
        clearFxRackChassis();
        return false;
    }
}

void ModularSession::clearFxRackChassis() noexcept
{
    const auto ownerKey = fxRackOwnerKey_;
    fxRackOwnerKey_ = 0;
    fxRackChassisJson_.clear();
    if (ownerKey == 0) return;
    try
    {
        const auto ownerIt = liveInstances_.find(ownerKey);
        if (ownerIt != liveInstances_.end())
        {
            if (auto* fx = dynamic_cast<FxRackIoModule*>(ownerIt->second.get()))
            {
                fx->reset();
                fx->chassis().fromJsonString(defaultFxRackChassisJson());
            }
        }
    }
    catch (...) {}
}

void ModularSession::reclaimRetired()
{
    if (!inAudioCallback_.load(std::memory_order_acquire))
    {
        engine_.reclaimRetired();
        retiredModules_.clear();
        retiredSamples_.clear();
    }
}

bool ModularSession::setModuleTuning(std::uint32_t instanceKey, const float* table128, std::size_t count)
{
    if (instanceKey == 0) return false;
    if (table128 == nullptr || count < 128)
    {
        liveTunings_.erase(instanceKey);
        if (const auto it = liveInstances_.find(instanceKey); it != liveInstances_.end())
        {
            if (auto* quant = dynamic_cast<QuantizerModule*>(it->second.get()))
                quant->resetTuningTable();
        }
        return true;
    }
    auto& arr = liveTunings_[instanceKey];
    for (std::size_t i = 0; i < 128; ++i) arr[i] = table128[i];
    if (const auto it = liveInstances_.find(instanceKey); it != liveInstances_.end())
    {
        if (auto* quant = dynamic_cast<QuantizerModule*>(it->second.get()))
            quant->setTuningTable(arr.data());
    }
    return true;
}

bool ModularSession::setModuleSample(std::uint32_t instanceKey,
                                     const float* left,
                                     const float* right,
                                     std::size_t numFrames,
                                     double sampleRate)
{
    if (instanceKey == 0 || left == nullptr || numFrames == 0) return false;
    auto data = std::make_shared<UserSampleData>();
    data->sampleRate = (sampleRate > 1000.0) ? sampleRate : 48000.0;
    data->left.assign(left, left + numFrames);
    if (right != nullptr)
        data->right.assign(right, right + numFrames);
    else
        data->right = data->left;

    if (const auto prev = liveSamples_.find(instanceKey); prev != liveSamples_.end() && prev->second)
        retiredSamples_.push_back(prev->second);
    liveSamples_[instanceKey] = data;

    if (const auto it = liveInstances_.find(instanceKey); it != liveInstances_.end() && it->second)
    {
        if (auto* sampler = dynamic_cast<UserSamplerModule*>(it->second.get()))
            sampler->setSamplePointer(data.get());
    }
    reclaimRetired();
    return true;
}

} // namespace abd::axmod::dsp
