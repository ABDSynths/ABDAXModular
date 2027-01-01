// Modelo UI del rack FX (8.6). No cambia el formato del patch: parte del JSON de fxRackPatch.
import { createEmptyFxRack, createEmptyFxRackSlot, fxRackOwnerId, FX_RACK_MODULE_ID, FX_RACK_SLOT_COUNT, FX_RACK_DEFAULT_TOPOLOGY, FX_RACK_DEFAULT_LIMITER_ENABLED, FX_RACK_DEFAULT_LIMITER_CEILING_DB } from '../io/fxRackPatch.mjs';
import { fxPickedSlotParams } from '../io/fxFactoryPresets.mjs';

export const FX_TOPOLOGIES = [
  { id: 0, label: 'Parallel' }, { id: 1, label: 'Cascade' }, { id: 2, label: 'Hybrid' },
  { id: 3, label: 'Serial' }, { id: 4, label: 'ParallelPairs' },
];

const P_KEYS = Array.from({ length: 12 }, (_, i) => `p${i + 1}`);

// Clave semántica del faceplate -> campo del slot. Cada motor sigue el orden que
// consume PolymorphicFxChassis::applySlotDspParams, no el orden hardware de
// fxCanonicalParams.js. Las claves que el motor no usa devuelven null.
const FX_SLOT_PARAM_FIELDS = Object.freeze({
  1: { time: 'p1', decay: 'p1', damp: 'p2', damping: 'p2', tone: 'p2', size: 'p3', preDelay: 'p4', lowCut: 'p5', loCut: 'p5' },
  2: { rate: 'p1', time: 'p1', intensity: 'p2', feedback: 'p2', fb: 'p2', echoVol: 'p3', reverb: 'p3', bass: 'p4', treble: 'p5' },
  3: { speed: 'p1', rate: 'p1', depth: 'p2', widthL: 'p2', widthR: 'p2', width: 'p3', spread: 'p3', phase: 'p3', noise: 'p4' },
  4: { time: 'p1', delay: 'p1', fb: 'p2', feedback: 'p2', sustain: 'p2', damp: 'p3', damping: 'p3', tone: 'p3', hiCut: 'p3', spread: 'p4', offset: 'p4' },
  5: { drive: 'p1', preAmp: 'p1', shape: 'p1', tone: 'p2', bias: 'p3', symmetry: 'p3', level: 'p4' },
  6: { speed: 'p1', rate: 'p1', fb: 'p2', feedback: 'p2', feed: 'p2', feedLC: 'p2', feedHC: 'p2', depth: 'p3', manual: 'p4', delay: 'p4', delayL: 'p4', delayR: 'p4' },
  7: { midGain: 'p1', loMidGain: 'p1', midFreq: 'p2', loMidFreq: 'p2', lowGain: 'p3', loShelfGain: 'p3', bassGain: 'p3', hiGain: 'p4', hiShelfGain: 'p4' },
  8: { thresh: 'p1', threshold: 'p1', threshLM: 'p1', timeConstant: 'p2', timeLM: 'p2', dcBias: 'p3', dcBiasLM: 'p3', ratio: 'p3', makeup: 'p4', outputGain: 'p4', outGainLM: 'p4', level: 'p4' },
  9: { cutoff: 'p1', baseFreq: 'p1', 'base freq': 'p1', reso: 'p2', drive: 'p3', envAmt: 'p4', envMod: 'p4', depth: 'p4' },
  10: { program: 'p1', level: 'p2', wetLevel: 'p2' },
  11: { revMode: 'p1', time: 'p2', chipMode: 'p3', level: 'p4', wetLevel: 'p4' },
  12: { rate: 'p1', depth: 'p2', chorusMode: 'p3' },
  13: { lowGain: 'p1', lowFreq: 'p2', highGain: 'p3', highFreq: 'p4', highQ: 'p5' },
  14: { revType: 'p1', revTime: 'p2', delayFeedback: 'p3', fb: 'p3', level: 'p4', damp: 'p5', damping: 'p5' },
  15: { rate: 'p1', depth: 'p2', chorusType: 'p3', feedback: 'p4', fb: 'p4', level: 'p5' },
  16: { delayMacro: 'p1', time: 'p2', feedback: 'p3', fb: 'p3', preLpf: 'p4', level: 'p5' },
  17: { rate: 'p1', depth: 'p2', feedback: 'p3', fb: 'p3' },
  18: { speed: 'p1', rate: 'p1', depth: 'p2' },
  19: { rate: 'p1', depth: 'p2', feedback: 'p3', fb: 'p3' },
  20: { time: 'p1', depth: 'p2', feedback: 'p3', fb: 'p3', delayMode: 'p4' },
  21: { drive: 'p1', level: 'p2' },
  22: { lowGain: 'p1', lowFreq: 'p2', highGain: 'p3', highFreq: 'p4' },
  23: { cutoff: 'p1', reso: 'p2', filterMode: 'p3' },
  24: { freqAlgo: 'p1', param1: 'p2', param2: 'p3', param3: 'p4' },
  25: { timeAlgo: 'p1', rate: 'p2', depth: 'p3', feedback: 'p4', fb: 'p4' },
  26: { rate: 'p1', depth: 'p2', slicerMode: 'p3', wave: 'p4' },
  27: { revMode: 'p1', damp: 'p2', damping: 'p2', size: 'p3', tone: 'p4' },
  28: { time: 'p1', character: 'p2', feedback: 'p3', fb: 'p3', delayMode: 'p4' },
  29: { drive: 'p1', saturation: 'p2', springMix: 'p3', bass: 'p4', treble: 'p5' },
  30: { rate: 'p1', bbdDrive: 'p2', chorusMode: 'p3', clockNoise: 'p4' },
  90: { time: 'p1', decay: 'p1', damp: 'p2', damping: 'p2', diffusion: 'p3', preDelay: 'p4' },
  91: { speed: 'p1', rate: 'p1', depth: 'p2', spread: 'p4' },
  92: { time: 'p1', feedback: 'p2', fb: 'p2', damp: 'p3', damping: 'p3' },
  93: { time: 'p1', scale: 'p2', feedback: 'p3', fb: 'p3', damping: 'p4', damp: 'p4', rate: 'p5', depth: 'p6' },
  94: { satMode: 'p1', drive: 'p2', level: 'p3' },
  95: { dacRate: 'p1', reconCutoff: 'p2' },
  99: { pedalType: 'p1', fxDepth: 'p2', fxTone: 'p3', ampTone: 'p4' },
  100: { delayType: 'p1', delayTime: 'p2', dlyHiCut: 'p3', delayLevel: 'p4' },
  101: { reverbType: 'p1', reverbTime: 'p2', preDelay: 'p3', reverbLevel: 'p4' },
});

export function fxSlotParamField(engine, key) {
  if (typeof key !== 'string' || !key) return null;
  if (key === 'mix') return 'mix';
  if (key === 'mode' || key === 'curve' || key === 'pingPong') return 'mode';
  if (/^p(?:[1-9]|1[0-2])$/.test(key)) return key;
  return FX_SLOT_PARAM_FIELDS[Number(engine) || 0]?.[key] || null;
}

const clamp = (v, lo, hi, fallback) => {
  const n = Number(v);
  return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : fallback;
};
const clampInt = (v, lo, hi, fallback) => Math.trunc(clamp(v, lo, hi, fallback));
const clone = (v) => JSON.parse(JSON.stringify(v));

export const findFxRackOwner = (modules) => (Array.isArray(modules) ? modules : []).find((m) => m?.moduleId === FX_RACK_MODULE_ID) || null;
export const isFxRackMultibus = (modules) => Number(findFxRackOwner(modules)?.params?.mode) === 1;
export const fxRackOwnerIdOf = (modules) => fxRackOwnerId(modules);

export function panelSlotFromChassis(slot, idx) {
  const s = slot || createEmptyFxRackSlot(idx);
  const params = {};
  for (const key of P_KEYS) params[key] = clamp(s[key], 0, 1, 0.5);
  return {
    slot: idx, engine: Math.trunc(Number(s.engine) || 0), algoId: String(s.algoId || ''), name: String(s.name || ''),
    bypass: Boolean(s.bypass), duck: Boolean(s.duck), duckAmount: clamp(s.duckAmt, 0, 1, 0.6),
    p1: params.p1, p2: params.p2, mix: clamp(s.mix, 0, 1, 1),
    chainTarget: clampInt(s.chain, -1, FX_RACK_SLOT_COUNT - 1, -1), params,
    presetIdx: Math.max(0, clampInt(s.preset, 0, 2147483647, 0)),
  };
}

export function panelSlotsFromFxRack(fxRack) {
  const raw = Array.isArray(fxRack?.chassis?.slots) ? fxRack.chassis.slots : [];
  const byIdx = new Map();
  for (const item of raw) if (Number.isInteger(item?.idx)) byIdx.set(item.idx, item);
  return Array.from({ length: FX_RACK_SLOT_COUNT }, (_, i) => panelSlotFromChassis(byIdx.get(i), i));
}

// Clona el estado con las 8 bahias en el formato exacto del patch (idx 0..7).
export function fxRackForOwner(fxRack, ownerId) {
  const base = fxRack?.chassis && Array.isArray(fxRack.chassis.slots) ? clone(fxRack) : createEmptyFxRack(ownerId);
  base.version = 1;
  base.ownerInstanceId = ownerId;
  const prev = Array.isArray(base.chassis.slots) ? base.chassis.slots : [];
  base.chassis.slotCount = FX_RACK_SLOT_COUNT;
  base.chassis.slots = Array.from({ length: FX_RACK_SLOT_COUNT }, (_, i) => {
    const found = prev.find((s) => s?.idx === i);
    return found ? { ...createEmptyFxRackSlot(i), ...found, idx: i } : createEmptyFxRackSlot(i);
  });
  return base;
}

export function fxRackWithSlotChange(fxRack, ownerId, bayIdx, update) {
  if (!ownerId || !Number.isInteger(bayIdx) || bayIdx < 0 || bayIdx >= FX_RACK_SLOT_COUNT) return null;
  const next = fxRackForOwner(fxRack, ownerId);
  const slot = next.chassis.slots[bayIdx];
  update(slot, bayIdx);
  return next;
}

export function fxRackWithPick(fxRack, ownerId, bayIdx, chosen) {
  if (!chosen || chosen.id === 'bypass') return fxRackWithRemove(fxRack, ownerId, bayIdx);
  const engine = Math.trunc(Number(chosen.rackEngine ?? chosen.eng ?? chosen.fxId ?? 1)) || 1;
  return fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
    const keep = { chain: slot.chain, duck: slot.duck, duckAmt: slot.duckAmt };
    Object.assign(slot, createEmptyFxRackSlot(bayIdx), fxPickedSlotParams(engine), keep,
      { engine, algoId: String(chosen.id || ''), name: String(chosen.name || ''), bypass: 0 });
  });
}

export const fxRackWithRemove = (fxRack, ownerId, bayIdx) => fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot, i) => {
  const empty = createEmptyFxRackSlot(i);
  for (const key of Object.keys(slot)) delete slot[key];
  Object.assign(slot, empty);
});

export const fxRackWithBypass = (fxRack, ownerId, bayIdx, bypass) => fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
  slot.bypass = bypass ? 1 : 0;
});

export const fxRackWithChain = (fxRack, ownerId, bayIdx, target) => fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
  slot.chain = clampInt(target, -1, FX_RACK_SLOT_COUNT - 1, -1);
});

export const fxRackWithMix = (fxRack, ownerId, bayIdx, mix) => fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
  slot.mix = clamp(mix, 0, 1, slot.mix ?? 1);
});

export function fxRackWithSlotParam(fxRack, ownerId, bayIdx, key, value) {
  return fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
    if (key === 'mix') slot.mix = clamp(value, 0, 1, slot.mix ?? 1);
    else if (key === 'mode') slot.mode = clampInt(value, 0, 15, slot.mode ?? 0);
    else if (P_KEYS.includes(key)) slot[key] = clamp(value, 0, 1, slot[key] ?? 0.5);
  });
}

export function fxRackWithSlotFields(fxRack, ownerId, bayIdx, fields = {}) {
  return fxRackWithSlotChange(fxRack, ownerId, bayIdx, (slot) => {
    for (const [key, value] of Object.entries(fields)) {
      if (key === 'bypass' || key === 'duck') slot[key] = value ? 1 : 0;
      else if (key === 'duckAmt') slot.duckAmt = clamp(value, 0, 1, slot.duckAmt ?? 0.6);
      else if (key === 'name') slot.name = String(value ?? '').replace(/"/g, '').slice(0, 31);
      else if (key === 'preset') slot.preset = Math.max(0, clampInt(value, 0, 2147483647, 0));
      else if (key === 'mode') slot.mode = clampInt(value, 0, 15, slot.mode ?? 0);
      else if (/^p(?:[1-9]|1[0-2])$/.test(key)) slot[key] = clamp(value, 0, 1, slot[key] ?? 0.5);
    }
  });
}

export function fxRackWithTopology(fxRack, ownerId, topology) {
  if (!ownerId) return null;
  const next = fxRackForOwner(fxRack, ownerId);
  next.chassis.topology = clampInt(topology, 0, 4, FX_RACK_DEFAULT_TOPOLOGY);
  return next;
}

export const FX_LIMITER_MIN_DB = -12;
export const FX_LIMITER_MAX_DB = 0;
export const fxRackLimiterCeilingDb = (value) => clamp(value, FX_LIMITER_MIN_DB, FX_LIMITER_MAX_DB, FX_RACK_DEFAULT_LIMITER_CEILING_DB);

export function fxRackLimiterState(fxRack) {
  const chassis = fxRack?.chassis;
  return {
    enabled: typeof chassis?.limiterEnabled === 'boolean' ? chassis.limiterEnabled : FX_RACK_DEFAULT_LIMITER_ENABLED,
    ceilingDb: fxRackLimiterCeilingDb(chassis?.limiterCeilingDb ?? FX_RACK_DEFAULT_LIMITER_CEILING_DB),
  };
}

export function fxRackWithLimiterEnabled(fxRack, ownerId, enabled) {
  if (!ownerId) return null;
  const next = fxRackForOwner(fxRack, ownerId);
  next.chassis.limiterEnabled = Boolean(enabled);
  return next;
}

export function fxRackWithLimiterCeilingDb(fxRack, ownerId, db) {
  if (!ownerId) return null;
  const next = fxRackForOwner(fxRack, ownerId);
  next.chassis.limiterCeilingDb = fxRackLimiterCeilingDb(db);
  return next;
}
