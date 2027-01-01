// Elegir un preset de fabrica en una bahia aplica sus parametros al slot y al sonido.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createEmptyFxRackSlot, normalizeFxRack } from '../WebUI/src/io/fxRackPatch.mjs';
import { serializeAbdmod } from '../WebUI/src/io/patchSerializer.mjs';
import { fxFactoryPresetParams, fxRackWithFactoryPreset } from '../WebUI/src/preview/fxRackFactoryPresets.mjs';
import { fxRackWithPick, fxRackWithSlotFields } from '../WebUI/src/preview/fxRackDockModel.mjs';
import { installSharedStubs } from './lib/testSharedStubs.mjs';
import { maxSampleDiff, rackWithSat, renderRack } from './lib/fxRackPresetTestHelpers.mjs';

installSharedStubs();
const { createFxRackFaceplateBridge } = await import('../WebUI/src/preview/fxRackDockContent.mjs');

test('elegir un preset de fabrica aplica sus parametros a la bahia y no solo cambia el indice', () => {
  const base = rackWithSat();
  const next = fxRackWithFactoryPreset(base, 'fx1', 0, 1);
  assert.equal(next.chassis.slots[0].preset, 1);
  assert.equal(next.chassis.slots[0].p1, 0.65);
  assert.equal(next.chassis.slots[0].p2, 0.3);
  assert.equal(next.chassis.slots[0].p3, 0.7, 'los parametros que el preset no toca se conservan');
  assert.equal(next.chassis.slots[0].algoId, 'tape_sat');
  assert.equal(base.chassis.slots[0].preset, 0, 'no muta el rack original');
  assert.equal(fxRackWithFactoryPreset(base, 'fx1', 0, 0).chassis.slots[0].p1, 0.35);

  assert.deepEqual(fxFactoryPresetParams(10, 2), { p1: 0.516, p2: 0.85 });
  assert.deepEqual(fxFactoryPresetParams(20, 1), { p1: 0.28, p2: 0.45, p3: 0.48, p4: 0.5 });
  assert.deepEqual(fxFactoryPresetParams(92, 2), { p1: 0.5, p2: 0.42, p3: 0.35, mode: 2 });
  assert.deepEqual(fxFactoryPresetParams(93, 2), { p1: 0.45, p2: 1 / 3, p3: 0.55, p4: 0.3, p5: 0.08, p6: 0.05, mode: 1 });
  assert.deepEqual(fxFactoryPresetParams(5, 2), { p1: 0.8, p2: 0.7 });
  assert.deepEqual(fxFactoryPresetParams(5, 9), { p1: 0.5, p2: 0.5 });

  const patched = fxRackWithSlotFields(base, 'fx1', 0, { p4: 0.9, mode: 2 });
  assert.equal(patched.chassis.slots[0].p4, 0.9);
  assert.equal(patched.chassis.slots[0].mode, 2);
  assert.equal('p13' in patched.chassis.slots[0], false);
});

test('el puente del faceplate muestra y guarda los parametros del preset en el patch', () => {
  const modules = [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];
  let live = rackWithSat();
  const changes = [];
  const bridge = createFxRackFaceplateBridge({
    getModules: () => modules, getFxRack: () => live, bayIdx: 0,
    onChange: (label, next) => { changes.push(label); live = next; return next; },
  });
  assert.equal(bridge.getState().drive, 0.5, 'antes del preset se leen los parametros actuales');
  bridge.loadPreset(1);
  assert.equal(bridge.getPresetIndex(), 1);
  assert.equal(bridge.getState().drive, 0.65, 'el faceplate muestra el parametro aplicado');
  assert.equal(bridge.getState().tone, 0.3, 'el faceplate muestra el segundo parametro aplicado');
  assert.equal(bridge.getState().bias, 0.7, 'lo que el preset no toca se conserva');
  assert.equal(changes.length, 1, 'el preset se guarda en el rack con un solo cambio');
  const saved = serializeAbdmod({ metadata: { name: 'preset prueba' }, modules, cables: [], fxRack: live });
  const slot = saved.fxRack.chassis.slots[0];
  assert.deepEqual([slot.preset, slot.p1, slot.p2, slot.p3], [1, 0.65, 0.3, 0.7], 'el patch guarda parametros e indice');
  assert.deepEqual(Object.keys(slot).sort(), Object.keys(createEmptyFxRackSlot(0)).sort(), 'el formato del patch no cambia');
});

test('elegir un efecto en una bahia deja aplicado su preset 0 en los parametros guardados', () => {
  const base = rackWithSat();
  Object.assign(base.chassis.slots[0], { preset: 3, p5: 0.9, mode: 2, mix: 0.4, chain: 2, duck: 1 });
  const next = fxRackWithPick(base, 'fx1', 0, { id: 'zita', rackEngine: 1, name: 'Zita Reverb' });
  const slot = next.chassis.slots[0];
  assert.deepEqual([slot.engine, slot.algoId, slot.preset], [1, 'zita', 0]);
  assert.deepEqual([slot.p1, slot.p2, slot.p3, slot.p4, slot.p5, slot.p6], [0.35, 0.45, 0.7, 0.2, 0.15, 0.5], 'preset 0 aplicado y parametros viejos borrados');
  assert.deepEqual([slot.mode, slot.mix, slot.chain, slot.duck], [0, 1, 2, 1]);
  assert.equal(slot.preset, 0, 'el indice tambien queda en el preset 0');
});

test('cargar una bahia antigua sin p1 aplica y guarda los parametros de su preset', () => {
  const modules = [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];
  const raw = { version: 1, ownerInstanceId: 'fx1', chassis: { slots: [{ idx: 0, engine: 1, algoId: 'zita', preset: 2 }] } };
  const norm = normalizeFxRack(raw, modules);
  const slot = norm.chassis.slots[0];
  assert.deepEqual([slot.preset, slot.p1, slot.p2], [2, 0.8, 0.7], 'sin p explicitos manda el preset');
  const manual = normalizeFxRack({ ...raw, chassis: { slots: [{ idx: 0, engine: 1, algoId: 'zita', preset: 2, p1: 0.2, p2: 0.6 }] } }, modules);
  assert.deepEqual([manual.chassis.slots[0].p1, manual.chassis.slots[0].p2], [0.2, 0.6], 'los p manuales se conservan');
});

test('el preset elegido en la bahia cambia la salida real del motor WASM', async () => {
  const base = rackWithSat();
  const rack0 = fxRackWithFactoryPreset(base, 'fx1', 0, 0);
  const rack1 = fxRackWithFactoryPreset(base, 'fx1', 0, 1);
  assert.notEqual(rack0.chassis.slots[0].p1, rack1.chassis.slots[0].p1, 'el preset cambia los parametros guardados');
  const a = await renderRack(rack0);
  const b = await renderRack(rack1);
  assert.ok(a.res.peakDb > -80 && b.res.peakDb > -80, 'ambos presets deben sonar');
  const maxDiff = maxSampleDiff(a, b);
  assert.ok(maxDiff > 1e-3, `dos presets de la misma bahia deben dar salidas distintas (diff ${maxDiff})`);
});
