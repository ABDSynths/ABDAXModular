// Helpers, motores derivados y conversores dinamicos de la tabla 9.7.1.

import { findAlgorithmByFxId } from '@abdsynths/shared/components/MultiBusFxRack/multiBusFxRegistry.js';

export const r5 = (v) => {
  const n = Number(v);
  return Math.round(Math.max(0, Math.min(1, Number.isFinite(n) ? n : 0)) * 100000) / 100000;
};
export const anyValue = (params, keys) => {
  if (!params || typeof params !== 'object') return undefined;
  for (const key of Array.isArray(keys) ? keys : [keys]) {
    let cur;
    if (Object.hasOwn(params, key)) cur = params[key];
    else {
      cur = params;
      for (const part of String(key).split('.')) {
        if (cur == null || typeof cur !== 'object' || !Object.hasOwn(cur, part)) { cur = undefined; break; }
        cur = cur[part];
      }
    }
    if (cur !== undefined && cur !== null && cur !== '') return cur;
  }
  return undefined;
};
export const rawValue = (params, keys) => {
  const v = anyValue(params, keys);
  if (v === undefined) return undefined;
  const n = Number(v);
  return Number.isFinite(n) ? n : undefined;
};
export const norm = (params, keys, max, base) => {
  const v = rawValue(params, keys);
  return v === undefined ? base : r5(v / max);
};
export const direct = (params, keys, base) => {
  const v = rawValue(params, keys);
  return v === undefined ? base : r5(v);
};
export const centered = (params, keys, max = 127, base = 0.5) => {
  const v = rawValue(params, keys);
  return v === undefined ? base : r5(0.5 + 0.5 * (v / max));
};
export const indexOf = (params, keys, base, lo = 0, hi = 127) => {
  const v = rawValue(params, keys);
  return v === undefined ? base : Math.max(lo, Math.min(hi, Math.round(v)));
};
export const isOff = (params, keys) => {
  const v = anyValue(params, keys);
  if (v === undefined) return false;
  if (typeof v === 'number') return v === 0;
  return /^(0|off|false|bypass|none|disable|disabled)$/i.test(String(v).trim());
};
export const isOn = (params, keys) => {
  const v = anyValue(params, keys);
  if (v === undefined) return false;
  if (typeof v === 'number') return v !== 0;
  return !/^(0|off|false|bypass|none|disable|disabled)$/i.test(String(v).trim());
};
export const mt32Chip = (p) => {
  const chip = rawValue(p, ['chipMode', 'chip_mode']);
  if (chip !== undefined) return chip >= 1 ? 0.5 : 0;
  const prof = rawValue(p, ['modelProfile', 'model_profile']);
  if (prof !== undefined) return Math.round(prof) === 1 || Math.round(prof) === 2 ? 0.5 : 0;
  const model = String(anyValue(p, ['model', 'variant']) ?? '').toLowerCase();
  return model ? (/cm|110/.test(model) ? 0 : 0.5) : 0.5;
};
export const junoMode = (p) => {
  const v = anyValue(p, ['chorusMode', 'chorus_mode', 'mode']);
  if (v === undefined) {
    const c1 = anyValue(p, ['chorus1', 'chorus_1']);
    const c2 = anyValue(p, ['chorus2', 'chorus_2']);
    if (c1 !== undefined || c2 !== undefined) {
      const on = (x) => x !== undefined && !/^(0|off|false|none)$/i.test(String(x).trim());
      const a = on(c1), b = on(c2);
      if (!a && !b) return null;
      return a && b ? 1 : (b ? 0.5 : 0);
    }
    return 0;
  }
  const text = String(v).trim().toUpperCase();
  if (/^-?\d+$/.test(text)) {
    const n = Number(text);
    if (n <= 0) return null;
    if (n === 1) return 0;
    if (n === 2) return 0.5;
    return 1;
  }
  if (text === 'OFF' || text === 'NONE' || text === 'BYPASS') return null;
  if (text.includes('+') || text.includes('BOTH')) return 1;
  if (text.includes('II') || text === '2') return 0.5;
  return 0;
};
export const virusMode = (v) => {
  if (v === undefined) return undefined;
  if (typeof v === 'number') return Math.max(0, Math.min(4, Math.round(v)));
  const s = String(v).trim().toUpperCase();
  if (s === 'OFF' || s === '0') return 0;
  if (s === 'DLY' || s === 'DELAY' || s === '1') return 1;
  if (s === 'REV2' || s === '2') return 2;
  if (s === 'REV3' || s === '3') return 3;
  if (s === 'REV4' || s === '4') return 4;
  const n = Number(s);
  return Number.isFinite(n) ? Math.max(0, Math.min(4, Math.round(n))) : undefined;
};
export const virusPingPong = (p) => {
  const keys = ['delayPingPong', 'delay_pingpong', 'pingPong', 'ping_pong', 'delayMode', 'delay_mode'];
  const v = anyValue(p, keys);
  if (typeof v === 'string' && /ping/i.test(v)) return 1;
  return isOn(p, keys) ? 1 : 0;
};

const ALGO_ENGINE = {
  roland_boss_reverb: 10, roland_mt32_reverb: 11, roland_multi_chorus: 12, roland_tone_eq: 13,
  roland_jv_reverb: 14, roland_jv_chorus: 15, roland_gs_delay: 16, ms2000_chorus_flanger: 17,
  ms2000_ensemble: 18, ms2000_phaser: 19, ms2000_delay: 20, ms2000_distortion: 21, ms2000_eq: 22,
  neuron_silver_filter: 23, neuron_silver_freq: 24, neuron_silver_time: 25, neuron_slicer: 26,
  golana_reverb: 27, iterum_delay: 28, re201_wdf: 29, kr106_chorus: 30,
  akai_eb16_reverb: 90, akai_eb16_mod: 91, akai_eb16_delay: 92, akai_s2000_delay: 93,
  virus_saturation: 94, roland_dac_32k: 95, space_echo: 2,
};
const REVERB1 = new Set(['zita', 'hall', 'plate', 'rich_plate', 'ambience', 'gated', 'reverse', 'chamber', 'room',
  'vintage_verb', 'deep_verb', 'flang_verb', 'chorus_verb', 'delay_verb', 'fdn', 'spring', 'akai_s56_reverb', 'akai_z48_reverb']);
const DELAY4 = new Set(['stereo_delay', 'tc_2290_3tap', 'tc_2290_4tap', 'mod_delay_verb', 'telray_delay', 'decim_delay',
  'analog_tape', 'shimmer_delay', 'granular_delay', 'ducking_delay', 'spectral_delay', 'akai_s56_delay', 'akai_z48_delay']);
const CHORUS3 = new Set(['stereo_chorus', 'bbd_chorus', 'dimension_d', 'solina', 'rotary', 'auto_pan', 'akai_s56_mod', 'akai_z48_modulation']);
const FLANGER6 = new Set(['stereo_flanger', 'stereo_phaser', 'ring_mod']);
const EQ7 = new Set(['midas_eq', 'shelf_filter', 'vitalizer', 'akai_z48_tone']);
const SAT5 = new Set(['tape_sat', 'rack_amp', 'multiband_dist', 'oversampled_dist', 'wave_shaper']);
const normalizeEngine = (rawId) => {
  const id = Math.trunc(Number(rawId) || 0);
  if (id >= 0 && id < 31) return id;
  const map = { 61: 10, 62: 11, 63: 12, 64: 13, 65: 14, 66: 15, 67: 16, 68: 17, 69: 18, 70: 19, 71: 20, 72: 21, 73: 22,
    74: 23, 75: 24, 76: 25, 77: 26, 78: 27, 79: 28, 80: 29, 81: 30, 82: 90, 83: 91, 90: 90, 91: 91, 92: 92, 93: 93,
    94: 94, 95: 95, 53: 1, 39: 2, 36: 3, 58: 5, 30: 7, 31: 8 };
  return map[id] ?? 0;
};
export const engineForAlgoId = (algoId, fxId = 0) => {
  if (Object.hasOwn(ALGO_ENGINE, algoId)) return ALGO_ENGINE[algoId];
  if (REVERB1.has(algoId)) return 1;
  if (DELAY4.has(algoId)) return 4;
  if (CHORUS3.has(algoId)) return 3;
  if (FLANGER6.has(algoId)) return 6;
  if (EQ7.has(algoId)) return 7;
  if (SAT5.has(algoId)) return 5;
  if (algoId === 'mood_filter') return 9;
  if (algoId === 'fair_comp' || algoId === 'akai_z48_dynamics' || algoId === 'noise_gate') return 8;
  return normalizeEngine(fxId);
};

export const abyssMind = (p) => {
  const slot = indexOf(p, ['slot', 'bay', 'index'], 1, 1, 4);
  const fxId = rawValue(p, ['fxId', `fx${slot}_type`, `fx${slot}Type`, 'type']);
  if (fxId === undefined || Math.round(fxId) <= 0) return { engine: 0, algoId: 'bypass', bypass: true };
  const idx = Math.round(fxId);
  const algo = findAlgorithmByFxId(idx);
  if (!algo) return { engine: 0, algoId: 'bypass', bypass: true };
  const rawP1 = rawValue(p, [`fx${slot}_param1`, `fx${slot}Param1`]);
  const rawP2 = rawValue(p, [`fx${slot}_param2`, `fx${slot}Param2`]);
  const p1 = rawP1 !== undefined ? r5(rawP1 / 255) : direct(p, ['p1'], 0.5);
  const p2 = rawP2 !== undefined ? r5(rawP2 / 255) : direct(p, ['p2'], 0.5);
  const rawMix = rawValue(p, ['mix', `fx${slot}_mix`, `fx${slot}Mix`, `fx${slot}_gain`, `fx${slot}Gain`, 'gain']);
  const mix = rawMix !== undefined ? r5(rawMix > 1 ? rawMix / 150 : rawMix) : 0.5;
  const fm = anyValue(p, ['fx_mode', 'fxMode', 'mode']);
  const bypass = p.bypass === true || (fm !== undefined && (Number(fm) === 2 || /bypass/i.test(String(fm))));
  return { engine: engineForAlgoId(algo.id, idx), algoId: algo.id, bypass, p: [p1, p2], mix };
};

const NEURONIK_TYPES = [
  null,
  { algoId: 'stereo_chorus', engine: 3, keys: ['chorus'] },
  { algoId: 'stereo_delay', engine: 4, keys: ['delay'] },
  { algoId: 'zita', engine: 1, keys: ['reverb'] },
  { algoId: 'tape_sat', engine: 5, keys: ['saturation'] },
  { algoId: 'fdn', engine: 1, keys: ['schroeder'] },
  { algoId: 'bbd_chorus', engine: 3, keys: ['junobbdchorus'] },
  { algoId: 'shelf_filter', engine: 7, keys: ['shelfeq'] },
  { algoId: 'ms2000_phaser', engine: 19, keys: ['phaser'] },
  { algoId: 'akai_eb16_reverb', engine: 90, keys: ['akaiderivedreverb'] },
  { algoId: 'akai_eb16_mod', engine: 91, keys: ['akaiderivedchorus'] },
  { algoId: 'akai_eb16_delay', engine: 92, keys: ['akaideriveddelay'] },
  { algoId: 'akai_s2000_delay', engine: 93, keys: ['akais2000delay', 'akais2000delayderived'] },
];
const neuronikType = (v) => {
  if (v === undefined) return null;
  const n = Number(v);
  if (Number.isFinite(n)) return Number.isInteger(n) ? (NEURONIK_TYPES[n] ?? null) : (NEURONIK_TYPES[Math.round(n)] ?? null);
  const text = String(v).toLowerCase().replace(/[^a-z0-9]/g, '');
  if (text === 'bypass' || text === 'off' || text === '') return { algoId: 'bypass', engine: 0, bypass: true };
  return NEURONIK_TYPES.find((t) => t && t.keys.includes(text)) ?? null;
};
export const neuronik = (p) => {
  const slot = indexOf(p, ['slot', 'bay', 'index'], 1, 1, 4);
  const typeVal = anyValue(p, [`fx${slot}Type`, `fx${slot}_type`, 'fxType', 'type', 'effectType']);
  const info = neuronikType(typeVal);
  if (!info) return { engine: 0, algoId: 'bypass', bypass: true };
  const pv = Array.from({ length: 12 }, (_, i) => direct(p, [`fx${slot}Param${i + 1}`, `fx${slot}_param${i + 1}`, `fxParam${i + 1}`, `p${i + 1}`], 0.5));
  const mix = direct(p, [`fx${slot}Mix`, `fx${slot}_mix`, 'mix'], 1);
  return { engine: info.engine, algoId: info.algoId, bypass: Boolean(info.bypass), p: pv, mix };
};
