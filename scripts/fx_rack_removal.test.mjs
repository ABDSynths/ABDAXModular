import test from 'node:test';
import assert from 'node:assert/strict';
import { planFxRackRemoval } from '../WebUI/src/preview/fxRackRemoval.mjs';
import { normalizeFxRack } from '../WebUI/src/io/fxRackPatch.mjs';
import { HistoryManager } from '../WebUI/src/preview/historyManager.mjs';
import { installSharedStubs } from './lib/testSharedStubs.mjs';

installSharedStubs();
const { createModuleEditWiring } = await import('../WebUI/src/preview/moduleEditWiring.mjs');
const { cloneState, openAddModuleModal } = await import('../WebUI/src/preview/rackState.mjs');

const rawFxRack = (engine = 1) => ({
  version: 1,
  ownerInstanceId: 'fx1',
  chassis: {
    topology: 3, slotCount: 8, limiterEnabled: true, limiterCeilingDb: -0.2,
    slots: [{ idx: 0, engine, algoId: engine ? 'zita' : 'bypass' }],
  },
});
const modules = [{ instanceId: 'vco1', moduleId: 'vco' }, { instanceId: 'fx1', moduleId: 'fx_rack_io' }];
const rackWith = (raw, mods = modules) => normalizeFxRack(raw, mods);

test('quitar el dueno con el rack con efectos pide confirmacion y borra el rack', () => {
  const rack = rackWith(rawFxRack(1));
  assert.ok(rack);
  const plan = planFxRackRemoval(rack, modules, ['fx1']);
  assert.equal(plan.rackRemoved, true);
  assert.equal(plan.needsConfirm, true);
  assert.equal(plan.nextFxRack, null);
});

test('quitar el dueno con el rack vacio no pide confirmacion', () => {
  const rack = rackWith(rawFxRack(0));
  const plan = planFxRackRemoval(rack, modules, ['fx1']);
  assert.equal(plan.rackRemoved, true);
  assert.equal(plan.needsConfirm, false);
  assert.equal(plan.nextFxRack, null);
});

test('quitar otro modulo deja el rack intacto y sin confirmacion', () => {
  const rack = rackWith(rawFxRack(1));
  const plan = planFxRackRemoval(rack, modules, ['vco1']);
  assert.equal(plan.rackRemoved, false);
  assert.equal(plan.needsConfirm, false);
  assert.equal(plan.nextFxRack.ownerInstanceId, 'fx1');
  assert.equal(plan.nextFxRack.chassis.slots[0].algoId, 'zita');
});

test('con dos fx_rack_io quitar el segundo deja el rack; quitar el dueno lo borra', () => {
  const mods = [...modules, { instanceId: 'fx2', moduleId: 'fx_rack_io' }];
  const rack = rackWith(rawFxRack(1), mods);
  const second = planFxRackRemoval(rack, mods, ['fx2']);
  assert.equal(second.rackRemoved, false);
  assert.equal(second.needsConfirm, false);
  assert.equal(second.nextFxRack.ownerInstanceId, 'fx1');
  const owner = planFxRackRemoval(rack, mods, ['fx1']);
  assert.equal(owner.rackRemoved, true);
  assert.equal(owner.needsConfirm, true);
  assert.equal(owner.nextFxRack, null);
});

test('un borrado solo de cables no toca el rack', () => {
  const rack = rackWith(rawFxRack(1));
  const plan = planFxRackRemoval(rack, modules, []);
  assert.equal(plan.rackRemoved, false);
  assert.equal(plan.needsConfirm, false);
  assert.equal(plan.nextFxRack.ownerInstanceId, 'fx1');
});

// Integracion de createModuleEditWiring.removeModules (via onRemoveModule) con
// HistoryManager real: el modal se representa por confirmFxRackRemoval, igual
// que lo cablea app.mjs a openFxRackRemoveConfirmModal.
const createRemoveRig = () => {
  const allModules = [
    { instanceId: 'vco1', moduleId: 'vco', params: { freq: 110 } },
    { instanceId: 'fx1', moduleId: 'fx_rack_io', params: { mode: 0 } },
    { instanceId: 'out1', moduleId: 'audio_out', params: {} },
  ];
  const makeCable = (fromInstance, fromPort, toInstance, toPort, color = null, normalled = false) => {
    const id = `${fromInstance}.${fromPort}->${toInstance}.${toPort}`;
    return { from: { instance: fromInstance, port: fromPort }, to: { instance: toInstance, port: toPort }, fromId: `${fromInstance}.${fromPort}`, toId: `${toInstance}.${toPort}`, color, normalled, id };
  };
  const initialCables = [
    makeCable('vco1', 'out', 'fx1', 'in_l'),
    makeCable('fx1', 'out_l', 'out1', 'in_l'),
  ];
  let cables = initialCables.map((c) => ({ ...c, from: { ...c.from }, to: { ...c.to } }));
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
  const macroAssignments = [];
  const notices = [];
  const paramSets = [];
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
  let confirmCalls = 0;
  let confirmResult = false;
  const wiring = createModuleEditWiring({
    allModules,
    cableManager,
    macroMap,
    audioCtrl,
    commit,
    getFxRack: () => fxRack,
    setFxRack: (next) => { fxRack = next; },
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
    cableManager,
    getCables: () => cables,
    getFxRack: () => fxRack,
    setConfirmResult: (value) => { confirmResult = value; },
    getConfirmCalls: () => confirmCalls,
  };
};

test('duplicar fx_rack_io se bloquea, avisa y conserva el dueno del rack', () => {
  const rig = createRemoveRig();
  const before = rig.allModules.length;
  assert.equal(rig.wiring.onDuplicateModule('fx1'), null);
  assert.equal(rig.allModules.length, before, 'no entra un segundo fx_rack_io');
  assert.equal(rig.notices.length, 1);
  assert.equal(rig.notices[0].severity, 'warning');
  assert.equal(rig.getFxRack().ownerInstanceId, 'fx1');
  assert.equal(rig.history.getStatus().undoCount, 0);
});

test('onToggleFxRackBypass alterna el bypass del dueno sin tocar fxRack y deja una entrada de historial', () => {
  const rig = createRemoveRig();
  const owner = rig.allModules.find((m) => m.moduleId === 'fx_rack_io');
  const res = rig.wiring.onToggleFxRackBypass();
  assert.equal(res, owner);
  assert.equal(owner.params.bypass, 1);
  assert.deepEqual(rig.paramSets, [['fx1', 'fx_rack_io', 'bypass', 1]], 'el motor recibe el parametro bypass');
  assert.deepEqual(rig.getFxRack(), rig.initial.fxRack, 'el bloque fxRack no cambia');
  assert.deepEqual(Object.keys(owner.params).sort(), ['bypass', 'mode'], 'no se anaden claves al patch');
  assert.equal(rig.history.getStatus().undoCount, 1);
  rig.wiring.onToggleFxRackBypass();
  assert.equal(owner.params.bypass, 0);
  assert.equal(rig.paramSets[1][3], 0);
});

test('la paleta bloquea anadir un segundo fx_rack_io y avisa', () => {
  const mods = [{ instanceId: 'fx1', moduleId: 'fx_rack_io', params: {} }];
  const specsById = new Map([['fx_rack_io', { id: 'fx_rack_io', metadata: { rack: { hp: 8 } }, ports: [] }]]);
  const notices = [];
  let pushed = 0;
  let selected = null;
  openAddModuleModal({
    specsById, allModules: mods, registerPorts: () => {}, portTypes: new Map(),
    cableManager: { cablesArray: [] }, history: { push: () => { pushed += 1; } },
    buildRows: () => {}, measureAvail: () => 1000, audioCtrl: { syncRack: () => {} },
    getFxRack: () => ({ ownerInstanceId: 'fx1' }),
    onNotice: (message, severity) => notices.push({ message, severity }),
    renderModulePaletteModal: (_specs, { onSelect }) => { selected = onSelect; return { remove: () => {} }; },
  });
  selected({ id: 'fx_rack_io' });
  assert.deepEqual(mods.map((m) => m.instanceId), ['fx1']);
  assert.equal(pushed, 0, 'no se anade ni se apila en historial');
  assert.equal(notices.length, 1);
  assert.equal(notices[0].severity, 'warning');
});

test('removeModules: cancelar el modal no borra nada ni deja entrada de historial', async () => {
  const rig = createRemoveRig();
  rig.setConfirmResult(false);

  const result = await rig.wiring.onRemoveModule('fx1');

  assert.equal(result, null);
  assert.equal(rig.getConfirmCalls(), 1, 'el modal se abre una vez porque el rack tiene efectos');
  assert.deepEqual(rig.allModules.map((m) => m.instanceId), ['vco1', 'fx1', 'out1']);
  assert.deepEqual(rig.getCables(), rig.initial.cables);
  assert.deepEqual(rig.macroMap, rig.initial.macros);
  assert.deepEqual(rig.getFxRack(), rig.initial.fxRack);
  assert.deepEqual(rig.macroAssignments, []);
  assert.equal(rig.history.getStatus().undoCount, 0);
  assert.equal(rig.history.undo(), null);
});

test('removeModules: confirmar el modal borra modulo, cables, macro y fxRack en una entrada y deshacer lo restaura', async () => {
  const rig = createRemoveRig();
  rig.setConfirmResult(true);

  const result = await rig.wiring.onRemoveModule('fx1');

  assert.deepEqual(result, rig.initial.cables.map((c) => c.id), 'devuelve los cables desconectados');
  assert.equal(rig.getConfirmCalls(), 1);
  assert.deepEqual(rig.allModules.map((m) => m.instanceId), ['vco1', 'out1'], 'el fx_rack_io sale del rack');
  assert.deepEqual(rig.getCables(), [], 'los cables del fx_rack_io se desconectan');
  assert.equal(rig.macroMap.macro_1, undefined, 'el macro asignado al fx_rack_io se borra');
  assert.deepEqual(rig.macroMap.macro_2, rig.initial.macros.macro_2, 'los macros de otros modulos siguen');
  assert.deepEqual(rig.macroAssignments, [[1, '', '', '', -1]], 'el motor libera el macro borrado');
  assert.equal(rig.getFxRack(), null, 'el fxRack se borra con su dueno');
  assert.equal(rig.history.getStatus().undoCount, 1, 'todo el borrado es una sola entrada de historial');
  assert.equal(rig.history.getStatus().redoCount, 0);

  const undone = rig.history.undo();
  assert.ok(undone);
  rig.restore(undone.state);

  assert.deepEqual(rig.allModules.map((m) => m.instanceId), ['vco1', 'fx1', 'out1']);
  assert.equal(rig.allModules[1].moduleId, 'fx_rack_io');
  assert.deepEqual(rig.getCables(), rig.initial.cables);
  assert.deepEqual(rig.macroMap, rig.initial.macros);
  assert.deepEqual(rig.getFxRack(), rig.initial.fxRack, 'vuelve el fxRack con sus efectos');
  assert.equal(rig.history.getStatus().undoCount, 0);
  assert.equal(rig.history.getStatus().redoCount, 1);
});
