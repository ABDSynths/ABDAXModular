// Presets y portapapeles del rack FX completo y de una bahia. El formato del patch no cambia.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createEmptyFxRack, createEmptyFxRackSlot, normalizeFxRack } from '../WebUI/src/io/fxRackPatch.mjs';
import { PRESET_KINDS, presetDir, presetFileName } from '../WebUI/src/io/presetStore.mjs';
import {
  buildFxBayPreset, buildFxRackPreset, fxRackWithBayPreset, fxRackWithRackPreset, isFxBaySlotEmpty, parseFxRackPreset,
} from '../WebUI/src/preview/fxRackPresetModel.mjs';
import { installSharedStubs } from './lib/testSharedStubs.mjs';

installSharedStubs();
const { createModuleEditWiring } = await import('../WebUI/src/preview/moduleEditWiring.mjs');

const rawRack = () => ({
  version: 1, ownerInstanceId: 'fx1',
  chassis: {
    topology: 3, slotCount: 8, limiterEnabled: true, limiterCeilingDb: -0.2,
    slots: [
      { idx: 0, engine: 1, algoId: 'zita', name: 'Hall', mix: 0.7, p1: 0.4, bypass: 0 },
      { idx: 2, engine: 6, algoId: 'stereo_delay', name: 'Eco', mix: 0.5, p2: 0.3, bypass: 1 },
    ],
  },
});
const rack = () => normalizeFxRack(rawRack(), [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }]);
const owner = () => [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];

test('preset de rack completo: ida y vuelta, 8 bahias, topologia y limitador', () => {
  const text = buildFxRackPreset({ name: 'Mi rack', chassis: rack().chassis, createdAt: '2026-01-01T00:00:00.000Z' });
  const res = parseFxRackPreset(text);
  assert.equal(res.ok, true);
  assert.equal(res.preset.kind, 'rack');
  assert.equal(res.preset.name, 'Mi rack');
  assert.equal(res.preset.chassis.slots.length, 8);
  assert.equal(res.preset.chassis.topology, 3);
  assert.equal(res.preset.chassis.limiterEnabled, true);
  assert.equal(res.preset.chassis.slots[0].algoId, 'zita');
  assert.equal(res.preset.chassis.slots[2].bypass, 1);
  assert.equal(res.preset.chassis.slots[7].algoId, 'bypass');
  assert.equal(PRESET_KINDS.fxrack.subdir, 'FxRacks');
  assert.ok(presetDir('fxrack', 'C:/work').endsWith('/Presets/FxRacks'));
  assert.equal(presetFileName('fxrack', 'Mi rack'), 'Mi rack.fxrackpreset.json');
});

test('preset de una bahia: guarda solo la bahia y al aplicarla se mueve a la bahia destino', () => {
  const slot = rack().chassis.slots[2];
  const text = buildFxBayPreset({ name: 'Eco', slot, createdAt: '2026-01-01T00:00:00.000Z' });
  const res = parseFxRackPreset(text);
  assert.equal(res.ok, true);
  assert.equal(res.preset.kind, 'bay');
  assert.equal(res.preset.slot.algoId, 'stereo_delay');
  assert.equal(res.preset.slot.idx, 0, 'el indice no viaja en el preset');
  assert.equal(PRESET_KINDS.fxbay.subdir, 'FxBays');
  const next = fxRackWithBayPreset(rack(), 'fx1', 5, res.preset.slot);
  assert.equal(next.chassis.slots[5].idx, 5);
  assert.equal(next.chassis.slots[5].algoId, 'stereo_delay');
  assert.equal(next.chassis.slots[0].algoId, 'zita', 'las demas bahias siguen');
  assert.equal(next.chassis.topology, 3);
});

test('pegar rack completo conserva el dueno y respeta la topologia bloqueada en Multibus', () => {
  const incoming = buildFxRackPreset({ name: 'Otro', chassis: { topology: 0, limiterEnabled: false, slots: [{ idx: 0, engine: 6, algoId: 'stereo_delay' }] } });
  const preset = parseFxRackPreset(incoming);
  const next = fxRackWithRackPreset(rack(), 'fx1', preset.preset.chassis, { keepTopology: true });
  assert.equal(next.ownerInstanceId, 'fx1');
  assert.equal(next.version, 1);
  assert.equal(next.chassis.topology, 3, 'Multibus conserva la topologia actual');
  assert.equal(next.chassis.slots[0].algoId, 'stereo_delay');
  assert.deepEqual(Object.keys(next).sort(), ['chassis', 'ownerInstanceId', 'version'], 'fxRack no gana claves');
  const free = fxRackWithRackPreset(rack(), 'fx1', preset.preset.chassis);
  assert.equal(free.chassis.topology, 0, 'en Loop entra la topologia del preset');
  assert.equal(createEmptyFxRack('fx1').version, 1);
  assert.equal(isFxBaySlotEmpty(createEmptyFxRackSlot(0)), true);
});

test('preset invalido: formato, version, tipo o JSON roto se rechazan', () => {
  assert.equal(parseFxRackPreset('{').ok, false);
  assert.equal(parseFxRackPreset(JSON.stringify({ format: 'otro', version: 1, kind: 'rack' })).ok, false);
  assert.equal(parseFxRackPreset(JSON.stringify({ format: 'abdm-fxrack-preset', version: 2, kind: 'rack' })).ok, false);
  assert.equal(parseFxRackPreset(JSON.stringify({ format: 'abdm-fxrack-preset', version: 1, kind: 'otro' })).ok, false);
  assert.equal(parseFxRackPreset(JSON.stringify({ format: 'abdm-fxrack-preset', version: 1, kind: 'rack', chassis: 'mal' })).ok, false);
});

test('copiar y pegar rack o bahia usa portapapeles propio y conserva el bloque fxRack', () => {
  const allModules = owner();
  let fxRack = rack();
  const commits = [];
  const notices = [];
  const wiring = createModuleEditWiring({
    allModules, getFxRack: () => fxRack, commitFxRack: (label, next) => { commits.push(label); fxRack = next; return next; },
    notify: (message, severity) => notices.push({ message, severity }),
  });
  wiring.onCopyFxRack();
  assert.equal(notices.at(-1).severity, 'success');
  const copied = JSON.stringify(fxRack);
  fxRack = normalizeFxRack({ ...rawRack(), chassis: { ...rawRack().chassis, topology: 0, slots: [] } }, allModules);
  wiring.onPasteFxRack();
  assert.equal(commits.at(-1), 'pegar rack fx');
  assert.equal(fxRack.ownerInstanceId, 'fx1');
  assert.equal(fxRack.chassis.topology, 3);
  assert.equal(fxRack.chassis.slots[0].algoId, 'zita');

  wiring.onCopyFxBay(0);
  assert.equal(notices.at(-1).severity, 'success');
  wiring.onPasteFxBay(4);
  assert.equal(commits.at(-1), 'pegar bahia fx 5');
  assert.equal(fxRack.chassis.slots[4].algoId, 'zita');
  assert.equal(fxRack.chassis.slots[4].idx, 4);
  assert.equal(JSON.stringify(fxRack).includes('ownerKey'), false);
  assert.notEqual(JSON.stringify(fxRack), copied, 'pegar una bahia no borra las demas');

  wiring.onCopyFxBay(7);
  assert.equal(notices.at(-1).severity, 'warning', 'una bahia vacia no se copia');
});
