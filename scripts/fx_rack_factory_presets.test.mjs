// Elegir un preset de fabrica en una bahia aplica sus parametros al slot y al sonido.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createEmptyFxRack, createEmptyFxRackSlot, normalizeFxRack } from '../WebUI/src/io/fxRackPatch.mjs';
import { parseAndValidateAbdmod, serializeAbdmod } from '../WebUI/src/io/patchSerializer.mjs';
import { fxFactoryPresetParams, fxRackWithFactoryPreset } from '../WebUI/src/preview/fxRackFactoryPresets.mjs';
import { fxRackLimiterState, fxRackWithPick, fxRackWithSlotFields } from '../WebUI/src/preview/fxRackDockModel.mjs';
import { installSharedStubs } from './lib/testSharedStubs.mjs';
import { renderPatchToWav } from '../WebUI/src/io/offlineBounce.mjs';
import { decodeWavHeaderAndSamples } from '../WebUI/src/io/wavCodec.mjs';
import { loadCatalog, readPatch } from './export/resolveExportGraph.mjs';

installSharedStubs();
const { createFxRackFaceplateBridge } = await import('../WebUI/src/preview/fxRackDockContent.mjs');
const { createFxRackLimiterControls } = await import('../WebUI/src/preview/fxRackLimiterControls.mjs');
const { createFxRackLimiterWiring } = await import('../WebUI/src/preview/fxRackLimiterWiring.mjs');
const { createModuleEditWiring } = await import('../WebUI/src/preview/moduleEditWiring.mjs');
const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const catalog = loadCatalog(path.join(root, 'specs', 'modules'));

const rackWithSat = () => {
  const rack = createEmptyFxRack('fx1');
  rack.chassis.limiterEnabled = false;
  rack.chassis.slots[0] = {
    ...createEmptyFxRackSlot(0), engine: 5, algoId: 'tape_sat', name: 'Sat',
    p1: 0.5, p2: 0.5, p3: 0.7, p4: 0.2, p5: 0.15,
  };
  return rack;
};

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

const fixture = readPatch(path.join(root, 'specs', 'fixtures', 'classic_mono_bass.abdmod'));
const modules = [...fixture.rack.modules, { instanceId: 'fx1', moduleId: 'fx_rack_io', params: { mode: 0, dry: 1, bypass: 0 } }];
const cables = fixture.cables.filter((c) => c.id !== 'c09' && c.id !== 'c10').concat([
  { id: 'c09', from: { instance: 'm_vu', port: 'thru' }, to: { instance: 'fx1', port: 'in_l' }, normalled: false },
  { id: 'c10', from: { instance: 'm_vu', port: 'thru' }, to: { instance: 'fx1', port: 'in_r' }, normalled: false },
  { id: 'c11', from: { instance: 'fx1', port: 'out_l' }, to: { instance: 'm_out', port: 'in_l' }, normalled: false },
  { id: 'c12', from: { instance: 'fx1', port: 'out_r' }, to: { instance: 'm_out', port: 'in_r' }, normalled: false },
]);
const patchFor = (rack) => {
  const raw = {
    format: 'abdmod', schemaVersion: 1, metadata: { name: 'preset prueba' },
    engine: { rackSkin: 'moog', polyphonyVoices: 1 },
    rack: { rowWidthHp: 84, modules }, cables, fxRack: rack,
  };
  const parsed = parseAndValidateAbdmod(raw, catalog);
  assert.equal(parsed.ok, true, `errores: ${parsed.errors?.join('; ')}`);
  return parsed.patch;
};
const wasmPath = path.join(root, 'WebUI', 'src', 'wasm', 'abdm_dsp.wasm');
const loadWasm = async () => { const buf = fs.readFileSync(wasmPath); return buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.byteLength); };
const renderRack = async (rack, durationSec = 0.4) => {
  const res = await renderPatchToWav({
    patch: patchFor(rack), catalog, durationSec, sampleRate: 48000, bitDepth: 16,
    midiEvents: [{ frame: 64, type: 'noteOn', note: 36, velocity: 0.9 }, { frame: 16000, type: 'noteOff', note: 36 }],
    loadWasm,
  });
  return { res, samples: decodeWavHeaderAndSamples(res.wavBuffer).channels[0] };
};
const maxSampleDiff = (a, b) => {
  let maxDiff = 0;
  for (let i = 0; i < Math.min(a.samples.length, b.samples.length); i++) maxDiff = Math.max(maxDiff, Math.abs(a.samples[i] - b.samples[i]));
  return maxDiff;
};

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

const rackWithEngine = (engine, algoId, extra = {}) => {
  const rack = createEmptyFxRack('fx1');
  rack.chassis.limiterEnabled = false;
  rack.chassis.slots[0] = { ...createEmptyFxRackSlot(0), engine, algoId, name: algoId, ...extra };
  return rack;
};

test('un motor con tabla de presets propia (Roland y Akai) cambia la salida real del WASM al elegir preset', async () => {
  const cases = [
    [10, 'roland_boss_reverb', { p1: 0.065, p2: 0.85, mix: 0.5 }],
    [92, 'akai_eb16_delay', { p1: 0.2, p2: 0.42, p3: 0.35, mode: 0, mix: 1 }],
  ];
  for (const [engine, algoId, extra] of cases) {
    const base = rackWithEngine(engine, algoId, extra);
    const rack0 = fxRackWithFactoryPreset(base, 'fx1', 0, 0);
    const rack1 = fxRackWithFactoryPreset(base, 'fx1', 0, 1);
    assert.notEqual(rack0.chassis.slots[0].p1, rack1.chassis.slots[0].p1, `${algoId}: el preset cambia p1`);
    const duration = engine === 92 ? 0.9 : 0.4;
    const a = await renderRack(rack0, duration);
    const b = await renderRack(rack1, duration);
    assert.ok(a.res.peakDb > -80 && b.res.peakDb > -80, `${algoId}: ambos presets deben sonar`);
    const maxDiff = maxSampleDiff(a, b);
    assert.ok(maxDiff > 1e-3, `${algoId}: dos presets propios deben dar salidas distintas (diff ${maxDiff})`);
  }
});

const makeFakeElement = (tag = 'span') => {
  const el = {
    tagName: tag.toUpperCase(), className: '', type: '', value: '', title: '', attrs: {}, children: [], listeners: {},
    setAttribute(key, value) { this.attrs[key] = String(value); },
    getAttribute(key) { return this.attrs[key] ?? null; },
    addEventListener(type, fn) { (this.listeners[type] ||= []).push(fn); },
    dispatch(type) { for (const fn of this.listeners[type] || []) fn({ preventDefault() {}, stopPropagation() {}, target: this }); },
    append(...nodes) { this.children.push(...nodes); },
    querySelector(selector) {
      const cls = selector.startsWith('.') ? selector.slice(1) : '';
      const find = (node) => {
        for (const child of node.children) {
          if (String(child.className).split(/\\s+/).includes(cls)) return child;
          const nested = find(child);
          if (nested) return nested;
        }
        return null;
      };
      return cls ? find(this) : null;
    },
  };
  el.classList = { toggle(cls, on) {
    const set = new Set(el.className.split(/\\s+/).filter(Boolean));
    if (on) set.add(cls); else set.delete(cls);
    el.className = [...set].join(' ');
  } };
  return el;
};

const loudSatRack = () => {
  const rack = createEmptyFxRack('fx1');
  rack.chassis.limiterEnabled = false;
  rack.chassis.limiterCeilingDb = -0.2;
  rack.chassis.slots[0] = {
    ...createEmptyFxRackSlot(0), engine: 5, algoId: 'tape_sat', name: 'Sat',
    p1: 1, p2: 0.5, p3: 0.5, p4: 1, p5: 0, mix: 1, mode: 3,
  };
  return rack;
};

test('mover el limitador desde el panel y desde el faceplate cambia la salida real del WASM', async () => {
  const previousDocument = globalThis.document;
  globalThis.document = { createElement: (tag) => makeFakeElement(tag) };
  try {
    const modules = [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];
    let live = loudSatRack();
    const commits = [];
    const panelWiring = createFxRackLimiterWiring({
      getModules: () => modules, getFxRack: () => live,
      commitFxRack: (label, next) => { commits.push(`panel:${label}`); live = next; return next; },
    });
    const faceWiring = createModuleEditWiring({
      allModules: modules, getFxRack: () => live, notify: () => {},
      commitFxRack: (label, next) => { commits.push(`face:${label}`); live = next; return next; },
    });

    const base = await renderRack(live);
    assert.ok(base.res.peakDb > -12, `la senal debe superar el techo -12 dB antes del limitador (peak ${base.res.peakDb} dB)`);

    // Panel: slider del limitador a -12 dB + boton para encenderlo.
    const panelCtrl = createFxRackLimiterControls({
      variant: 'panel', ...fxRackLimiterState(live),
      onToggle: panelWiring.onToggleFxRackLimiter, onCeiling: panelWiring.onFxRackLimiterCeiling,
    });
    panelCtrl.querySelector('.abdm-fx-limiter-btn').dispatch('click');
    const panelRange = panelCtrl.querySelector('.abdm-fx-limiter-range');
    panelRange.value = '-12';
    panelRange.dispatch('input');
    assert.equal(live.chassis.limiterEnabled, true, 'el boton del panel enciende el limitador');
    assert.equal(live.chassis.limiterCeilingDb, -12, 'el slider del panel mueve el techo');
    assert.ok(commits.some((c) => c.startsWith('panel:limitador')), 'el panel guarda el cambio');
    const panelAudio = await renderRack(live);
    assert.ok(maxSampleDiff(base, panelAudio) > 1e-3, `el limitador desde el panel debe cambiar la salida (diff ${maxSampleDiff(base, panelAudio)})`);
    assert.ok(panelAudio.res.peakDb < base.res.peakDb, `el limitador del panel baja el pico (${base.res.peakDb} -> ${panelAudio.res.peakDb})`);

    // Faceplate: mismo control en variante face, con los handlers del modulo fx_rack_io.
    live = loudSatRack();
    const faceCtrl = createFxRackLimiterControls({
      variant: 'face', ...fxRackLimiterState(live),
      onToggle: faceWiring.onToggleFxRackLimiter, onCeiling: faceWiring.onFxRackLimiterCeiling,
    });
    const faceRange = faceCtrl.querySelector('.abdm-fx-limiter-range');
    faceRange.value = '-12';
    faceRange.dispatch('input');
    faceCtrl.querySelector('.abdm-fx-limiter-btn').dispatch('click');
    assert.equal(live.chassis.limiterEnabled, true, 'el boton del faceplate enciende el limitador');
    assert.equal(live.chassis.limiterCeilingDb, -12, 'el slider del faceplate mueve el techo');
    assert.ok(commits.some((c) => c.startsWith('face:limitador')), 'el faceplate guarda el cambio');
    const faceAudio = await renderRack(live);
    assert.ok(maxSampleDiff(base, faceAudio) > 1e-3, `el limitador desde el faceplate debe cambiar la salida (diff ${maxSampleDiff(base, faceAudio)})`);
    assert.ok(faceAudio.res.peakDb < base.res.peakDb, `el limitador del faceplate baja el pico (${base.res.peakDb} -> ${faceAudio.res.peakDb})`);
    assert.ok(maxSampleDiff(panelAudio, faceAudio) < 1e-5, 'ambos caminos producen el mismo audio con el mismo techo');
  } finally {
    if (previousDocument === undefined) delete globalThis.document;
    else globalThis.document = previousDocument;
  }
});

test('recargar un patch con p1/p2 manuales conserva esos ajustes y su sonido', async () => {
  const manual0 = rackWithSat();
  Object.assign(manual0.chassis.slots[0], { p1: 0.9, p2: 0.8, preset: 0 });
  const manual1 = rackWithSat();
  Object.assign(manual1.chassis.slots[0], { p1: 0.9, p2: 0.8, preset: 1 });
  const preset1 = rackWithSat();
  Object.assign(preset1.chassis.slots[0], { p1: 0.65, p2: 0.3, preset: 1 });
  const a = await renderRack(manual0);
  const b = await renderRack(manual1);
  assert.ok(a.res.peakDb > -80, 'el patch manual debe sonar');
  assert.ok(maxSampleDiff(a, b) < 1e-5, 'el indice de preset no debe pisar los p manuales al recargar');
  const c = await renderRack(preset1);
  assert.ok(maxSampleDiff(a, c) > 1e-3, 'los p manuales deben sonar distintos de los del preset');
});
