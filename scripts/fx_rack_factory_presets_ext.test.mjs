// Pruebas WASM extendidas de presets, limitador y recarga manual del rack FX.
import test from 'node:test';
import assert from 'node:assert/strict';
import { createEmptyFxRack, createEmptyFxRackSlot } from '../WebUI/src/io/fxRackPatch.mjs';
import { fxRackWithFactoryPreset } from '../WebUI/src/preview/fxRackFactoryPresets.mjs';
import { fxRackLimiterState } from '../WebUI/src/preview/fxRackDockModel.mjs';
import { installSharedStubs } from './lib/testSharedStubs.mjs';
import { maxSampleDiff, rackWithEngine, rackWithSat, renderRack } from './lib/fxRackPresetTestHelpers.mjs';

installSharedStubs();
const { createFxRackLimiterControls } = await import('../WebUI/src/preview/fxRackLimiterControls.mjs');
const { createFxRackLimiterWiring } = await import('../WebUI/src/preview/fxRackLimiterWiring.mjs');
const { createModuleEditWiring } = await import('../WebUI/src/preview/moduleEditWiring.mjs');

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
          if (String(child.className).split(/\s+/).includes(cls)) return child;
          const nested = find(child);
          if (nested) return nested;
        }
        return null;
      };
      return cls ? find(this) : null;
    },
  };
  el.classList = { toggle(cls, on) {
    const set = new Set(el.className.split(/\s+/).filter(Boolean));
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
