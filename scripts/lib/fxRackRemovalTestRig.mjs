import assert from 'node:assert/strict';
import { normalizeFxRack } from '../../WebUI/src/io/fxRackPatch.mjs';
import { HistoryManager } from '../../WebUI/src/preview/historyManager.mjs';
import { installSharedStubs } from './testSharedStubs.mjs';

installSharedStubs();
const { createModuleEditWiring } = await import('../../WebUI/src/preview/moduleEditWiring.mjs');
const { cloneState } = await import('../../WebUI/src/preview/rackState.mjs');

export const createRemoveRig = () => {
  const allModules = [
    { instanceId: 'vco1', moduleId: 'vco', params: { freq: 110 } },
    { instanceId: 'fx1', moduleId: 'fx_rack_io', params: { mode: 0 } },
    { instanceId: 'out1', moduleId: 'audio_out', params: {} },
  ];
  const makeCable = (fromInstance, fromPort, toInstance, toPort, color = null, normalled = false) => {
    const id = `${fromInstance}.${fromPort}->${toInstance}.${toPort}`;
    return { from: { instance: fromInstance, port: fromPort }, to: { instance: toInstance, port: toPort }, fromId: `${fromInstance}.${fromPort}`, toId: `${toInstance}.${toPort}`, color, normalled, id };
  };
  let cables = [
    makeCable('vco1', 'out', 'fx1', 'in_l'),
    makeCable('fx1', 'out_l', 'out1', 'in_l'),
  ];
  const macroMap = {
    macro_1: { instanceId: 'fx1', paramId: 'dry' },
    macro_2: { instanceId: 'vco1', paramId: 'freq' },
  };
  let fxRack = normalizeFxRack({
    version: 1, ownerInstanceId: 'fx1',
    chassis: {
      topology: 1, slotCount: 8, limiterEnabled: true, limiterCeilingDb: -0.2,
      slots: [{ idx: 0, engine: 1, algoId: 'zita', mix: 0.75, p1: 0.3 }],
    },
  }, allModules);
  assert.ok(fxRack, 'el fixture debe tener un fxRack valido');
  const initial = {
    modules: structuredClone(allModules),
    cables: structuredClone(cables),
    macros: structuredClone(macroMap),
    fxRack: structuredClone(fxRack),
  };
  const cableManager = {
    get cablesArray() { return cables; },
    disconnectCable(id) { cables = cables.filter((c) => c.id !== id); },
  };
  const macroAssignments = [], notices = [], paramSets = [];
  const audioCtrl = { assignMacro: (...args) => macroAssignments.push(args), setParam: (...args) => paramSets.push(args) };
  const history = new HistoryManager({ maxSteps: 8, coalesceMs: 0 });
  const snapshot = () => cloneState(allModules, cableManager.cablesArray, macroMap, { name: 'test' }, fxRack);
  history.init(snapshot());
  const commit = (label, mutate) => {
    const res = mutate();
    if (!res) return null;
    history.push(snapshot(), label, { nowMs: Date.now() });
    return res;
  };
  let confirmCalls = 0, confirmResult = false;
  const wiring = createModuleEditWiring({
    allModules, cableManager, macroMap, audioCtrl, commit,
    getFxRack: () => fxRack, setFxRack: (next) => { fxRack = next; },
    confirmFxRackRemoval: async () => { confirmCalls += 1; return confirmResult; },
    notify: (message, severity) => notices.push({ message, severity }),
  });
  const restore = (state) => {
    allModules.length = 0;
    allModules.push(...state.rack.modules.map((m) => ({ ...m, params: { ...(m.params ?? {}) } })));
    for (const key of Object.keys(macroMap)) delete macroMap[key];
    Object.assign(macroMap, state.macros ?? {});
    fxRack = state.fxRack ? structuredClone(state.fxRack) : null;
    cables = state.cables.map((c) => makeCable(c.from.instance, c.from.port, c.to.instance, c.to.port, c.color ?? null, Boolean(c.normalled)));
  };
  return {
    allModules, macroMap, macroAssignments, notices, paramSets, history, wiring, initial, restore,
    cableManager, getCables: () => cables, getFxRack: () => fxRack,
    setConfirmResult: (value) => { confirmResult = value; },
    getConfirmCalls: () => confirmCalls,
  };
};
