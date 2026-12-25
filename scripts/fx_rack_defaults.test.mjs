// La topologia y el limitador iniciales coinciden con el chasis C++ y su JSON por defecto.
import test from 'node:test';
import assert from 'node:assert/strict';
import {
  FX_RACK_DEFAULT_LIMITER_CEILING_DB, FX_RACK_DEFAULT_LIMITER_ENABLED, FX_RACK_DEFAULT_TOPOLOGY,
  createEmptyFxRack, normalizeFxRack,
} from '../WebUI/src/io/fxRackPatch.mjs';
import { fxRackWithInternalReplacement } from '../WebUI/src/io/fxRackEquivalence.mjs';
import { fxRackLimiterState, fxRackWithLimiterCeilingDb, fxRackWithLimiterEnabled, fxRackWithTopology } from '../WebUI/src/preview/fxRackDockModel.mjs';
import { serializeAbdmod } from '../WebUI/src/io/patchSerializer.mjs';

const modules = [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];

test('rack vacio WebUI: Serial, limitador activo y techo -0.2 dB como el chasis y el JSON del motor', () => {
  assert.equal(FX_RACK_DEFAULT_TOPOLOGY, 3);
  assert.equal(FX_RACK_DEFAULT_LIMITER_ENABLED, true);
  assert.equal(FX_RACK_DEFAULT_LIMITER_CEILING_DB, -0.2);
  const empty = createEmptyFxRack('fx1');
  assert.equal(empty.chassis.topology, 3);
  assert.equal(empty.chassis.limiterEnabled, true);
  assert.equal(empty.chassis.limiterCeilingDb, -0.2);
  assert.equal(empty.chassis.slots.length, 8);
});

test('normalizar un chasis sin topologia ni limitador usa los mismos valores por defecto', () => {
  const norm = normalizeFxRack({ version: 1, ownerInstanceId: 'fx1', chassis: { slots: [] } }, modules);
  assert.equal(norm.chassis.topology, 3);
  assert.equal(norm.chassis.limiterEnabled, true);
  assert.equal(norm.chassis.limiterCeilingDb, -0.2);
});

test('sustituir efectos internos sin rack previo parte de los mismos valores por defecto', () => {
  const active = fxRackWithInternalReplacement(null, [{ effect: 'juno.chorus' }], { ownerInstanceId: 'fx1' });
  assert.equal(active.chassis.topology, 3);
  assert.equal(active.chassis.limiterEnabled, true);
  assert.equal(active.chassis.limiterCeilingDb, -0.2);
});

test('el limitador se edita con las claves existentes y limita el techo entre -12 y 0 dB', () => {
  const base = fxRackWithTopology(createEmptyFxRack('fx1'), 'fx1', 3);
  const off = fxRackWithLimiterEnabled(base, 'fx1', false);
  assert.equal(off.chassis.limiterEnabled, false);
  assert.equal(off.chassis.limiterCeilingDb, -0.2);
  assert.equal(fxRackLimiterState(off).enabled, false);
  const deep = fxRackWithLimiterCeilingDb(off, 'fx1', -8.5);
  assert.equal(deep.chassis.limiterEnabled, false);
  assert.equal(deep.chassis.limiterCeilingDb, -8.5);
  assert.equal(fxRackWithLimiterCeilingDb(base, 'fx1', -30).chassis.limiterCeilingDb, -12);
  assert.equal(fxRackWithLimiterCeilingDb(base, 'fx1', 3).chassis.limiterCeilingDb, 0);
  assert.equal(fxRackWithLimiterCeilingDb(base, 'fx1', 'mal').chassis.limiterCeilingDb, -0.2);
  const on = fxRackWithLimiterEnabled(deep, 'fx1', true);
  assert.equal(on.chassis.limiterEnabled, true);
  assert.equal(on.chassis.limiterCeilingDb, -8.5);
  assert.deepEqual(Object.keys(on.chassis).sort(), Object.keys(base.chassis).sort());
});

test('mover el limitador no anade claves al fxRack, al chasis ni al patch guardado', () => {
  const base = createEmptyFxRack('fx1');
  const moved = fxRackWithLimiterEnabled(fxRackWithLimiterCeilingDb(base, 'fx1', -6.5), 'fx1', false);
  assert.deepEqual(Object.keys(moved).sort(), Object.keys(base).sort());
  assert.deepEqual(Object.keys(moved.chassis).sort(), Object.keys(base.chassis).sort());
  assert.deepEqual(Object.keys(moved.chassis.slots[0]).sort(), Object.keys(base.chassis.slots[0]).sort());
  assert.deepEqual(Object.keys(moved.chassis).sort(), ['limiterCeilingDb', 'limiterEnabled', 'slotCount', 'slots', 'topology']);
  const save = (fxRack) => serializeAbdmod({ metadata: { name: 'lim' }, modules, cables: [], fxRack });
  const savedBase = save(base);
  const savedMoved = save(moved);
  assert.deepEqual(Object.keys(savedMoved).sort(), Object.keys(savedBase).sort());
  assert.deepEqual(Object.keys(savedMoved.fxRack).sort(), Object.keys(savedBase.fxRack).sort());
  assert.deepEqual(Object.keys(savedMoved.fxRack.chassis).sort(), Object.keys(savedBase.fxRack.chassis).sort());
  assert.equal(savedMoved.fxRack.chassis.limiterEnabled, false);
  assert.equal(savedMoved.fxRack.chassis.limiterCeilingDb, -6.5);
});
