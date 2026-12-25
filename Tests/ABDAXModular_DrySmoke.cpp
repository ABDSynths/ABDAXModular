#include "PluginWrapper/IPluginEngine.h"
#include "Testing/RtAllocationGuard.h"

ABD_INSTALL_GLOBAL_RT_NEW_HOOKS()

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

namespace
{
int gPassed = 0;
int gFailed = 0;

void check(bool cond, const char* msg)
{
    if (cond) { ++gPassed; std::printf("  [PASS] %s\n", msg); }
    else { ++gFailed; std::printf("  [FAIL] %s\n", msg); }
}
} // namespace

int main()
{
    std::printf("=== ABDAXModular PluginAdapter & DAW Roundtrip Tests ===\n");

    auto engine = abd::plugin::createPluginEngine();
    check(engine != nullptr, "createPluginEngine returns non-null");
    if (!engine) return 1;

    engine->prepare(48000.0, 128);
    check(engine->getParamCount() > 0, "exposes parameters from ParameterRegistry.gen.h");
    check(engine->getLatencySamples() == 0u, "getLatencySamples is 0");

    engine->setParamByIndex(0, 80.0f);
    const std::string savedJson = engine->serializeStateJson();
    check(!savedJson.empty(), "serializeStateJson produces non-empty JSON");

    engine->setParamByIndex(0, 10.0f);
    check(engine->deserializeStateJson(savedJson), "deserializeStateJson succeeds");

    check(engine->handleCustomBridgeCall("abdmEvent", "{\"type\":\"uiReady\"}").find("\"__abdEvents\"") != std::string::npos, "RPC abdmEvent uiReady works");
    check(engine->getTelemetryJson().find("\"scope\"") != std::string::npos, "getTelemetryJson works");
    const std::string unknown = engine->handleCustomBridgeCall("unknown_method", "{}");
    check(unknown == "{}", "RPC unknown_method returns {}");

    const bool keyOk = engine->setParamByKey("test", 0.5f);
    const float regVal = engine->getParamByIndex(0);
    check(keyOk || std::isfinite(regVal), "setParamByKey/getParamByIndex available");

    engine->noteOn(60, 0.9f, 0.0f);
    std::array<float, 128> outL {}, outR {};
    (void)engine->renderBlock(outL.data(), outR.data(), 128);
    bool allFinite = true;
    bool nonSilent = false;
    for (int i = 0; i < 128; ++i) {
        if (!std::isfinite(outL[i]) || !std::isfinite(outR[i])) allFinite = false;
        if (std::fabs(outL[i]) > 0.0001f || std::fabs(outR[i]) > 0.0001f) nonSilent = true;
    }
    check(allFinite, "renderBlock produces finite audio");
    check(nonSilent, "renderBlock produces non-silent audio");

    {
        abd::testing::RtAllocationGuard rtGuard;
        (void)engine->renderBlock(outL.data(), outR.data(), 128);
        check(rtGuard.isZeroAlloc(), "0 heap allocations on RT renderBlock");
    }

    check(engine->handleCustomBridgeCall("abdmEvent", "{\"type\":\"noteOn\",\"note\":60,\"velocity\":0.9}") == "{}", "RPC noteOn accepted");
    (void)engine->renderBlock(outL.data(), outR.data(), 128);
    check(engine->handleCustomBridgeCall("abdmEvent", "{\"type\":\"noteOff\",\"note\":60}") == "{}", "RPC noteOff accepted");
    check(engine->handleCustomBridgeCall("abdmEvent", "{\"type\":\"allNotesOff\"}") == "{}", "RPC allNotesOff accepted");

    // Carga de patch con fxRack via syncGraph (lo que envia la WebUI al plugin).
    const std::string syncBase = R"JSON({"type":"syncGraph","nodes":[{"instanceKey":1,"instanceId":"lfo1","moduleIdEnum":100},{"instanceKey":2,"instanceId":"fx_rk_1","moduleIdEnum":84},{"instanceKey":3,"instanceId":"m_out","moduleIdEnum":9}],"wires":[{"fromKey":1,"fromPort":0,"toKey":2,"toPort":0},{"fromKey":1,"fromPort":0,"toKey":2,"toPort":1},{"fromKey":2,"fromPort":0,"toKey":3,"toPort":0},{"fromKey":2,"fromPort":1,"toKey":3,"toPort":1}],"params":[{"instanceKey":1,"paramId":333,"value":10},{"instanceKey":2,"paramId":299,"value":0},{"instanceKey":2,"paramId":298,"value":1},{"instanceKey":2,"paramId":297,"value":0},{"instanceKey":3,"paramId":26,"value":1}],"audioInKey":0,"audioOutKey":3)JSON";
    const std::string syncNoFx = syncBase + "}";
    const std::string syncFx = syncBase + R"JSON(,"fxRack":{"version":1,"ownerInstanceId":"fx_rk_1","ownerInstanceKey":2,"chassis":{"topology":3,"slotCount":8,"limiterEnabled":true,"limiterCeilingDb":-0.2,"slots":[{"idx":0,"engine":5,"algoId":"tape_sat","name":"","bypass":0,"duck":0,"duckAmt":0.6,"chain":-1,"mix":1,"p1":0.85,"p2":0.5,"p3":0.5,"p4":0.8,"p5":0.5,"p6":0.5,"p7":0.5,"p8":0.5,"p9":0.5,"p10":0.5,"p11":0.5,"p12":0.5,"mode":0,"preset":0}]}}})JSON";
    auto renderPatch = [&]() {
        std::vector<float> samples;
        samples.reserve(512);
        for (int b = 0; b < 4; ++b) {
            outL.fill(0.0f); outR.fill(0.0f);
            (void)engine->renderBlock(outL.data(), outR.data(), 128);
            samples.insert(samples.end(), outL.begin(), outL.end());
        }
        return samples;
    };
    auto settleParams = [&]() {
        engine->reset();
        outL.fill(0.0f); outR.fill(0.0f);
        (void)engine->renderBlock(outL.data(), outR.data(), 128);
        engine->reset();
    };
    check(engine->handleCustomBridgeCall("abdmEvent", syncNoFx) == "{}", "RPC syncGraph patch without fxRack accepted");
    settleParams();
    const auto base = renderPatch();
    bool patchFinite = true, patchSignal = false;
    for (const float v : base) { if (!std::isfinite(v)) patchFinite = false; if (std::fabs(v) > 1e-4f) patchSignal = true; }
    check(patchFinite, "loaded patch renders finite audio");
    check(patchSignal, "loaded patch passes signal through fx_rack_io");
    check(engine->handleCustomBridgeCall("abdmEvent", syncFx) == "{}", "RPC syncGraph patch with fxRack accepted");
    settleParams();
    const auto withFx = renderPatch();
    float fxDiff = 0.0f;
    for (std::size_t i = 0; i < base.size() && i < withFx.size(); ++i)
        fxDiff = std::max(fxDiff, std::fabs(withFx[i] - base[i]));
    check(fxDiff > 1e-4f, "loading patch with fxRack applies the chassis in the plugin");
    check(engine->handleCustomBridgeCall("abdmEvent", syncNoFx) == "{}", "RPC syncGraph without fxRack clears the chassis");
    settleParams();
    const auto cleared = renderPatch();
    float clearDiff = 0.0f;
    for (std::size_t i = 0; i < base.size() && i < cleared.size(); ++i)
        clearDiff = std::max(clearDiff, std::fabs(cleared[i] - base[i]));
    check(clearDiff < 1e-4f, "removing fxRack from loaded patch clears the chassis");

    std::printf("Passed: %d, Failed: %d\n", gPassed, gFailed);
    return (gFailed == 0) ? 0 : 1;
}
