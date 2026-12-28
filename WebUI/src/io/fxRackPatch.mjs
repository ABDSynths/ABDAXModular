// Guardado y carga del rack FX externo (modulo fx_rack_io) en el patch .abdmod.
// Formato y reglas: ABDShared/Docs/status/PENDIENTES_REVISION_MOTORES_DSPEFFECTS_Y_MODULOS_CV.md, 8.5 y 9.
import { fxFactoryPresetParams } from './fxFactoryPresets.mjs';

export const FX_RACK_MODULE_ID = 'fx_rack_io';
export const FX_RACK_VERSION = 1;
// Valores iniciales del chasis y del JSON por defecto del motor (Serial, limitador activo a -0.2 dB).
export const FX_RACK_DEFAULT_TOPOLOGY = 3;
export const FX_RACK_DEFAULT_LIMITER_ENABLED = true;
export const FX_RACK_DEFAULT_LIMITER_CEILING_DB = -0.2;
export const isFxRackModuleId = (moduleId) => String(moduleId ?? '').trim() === FX_RACK_MODULE_ID;
export const hasFxRackModule = (modules = []) => Array.isArray(modules) && modules.some((m) => isFxRackModuleId(m?.moduleId));
export const FX_RACK_REPLACE_INTERNAL_FIELD = 'replaceInternalFx';
const SLOT_COUNT = 8;

// Codigos de PolymorphicFxEngine: 0..30, Akai 90..95 y Roland SYS-1m 96..98. El 0 es bypass.
const VALID_ENGINES = new Set([...Array.from({ length: 31 }, (_, i) => i), 90, 91, 92, 93, 94, 95, 96, 97, 98]);
// Algoritmos del catalogo de ABDShared (multiBusFxRegistry.js) mas bypass.
const KNOWN_ALGOS = new Set([
  'bypass', 'hall', 'plate', 'rich_plate', 'ambience', 'gated', 'reverse', 'chamber', 'room', 'vintage_verb', 'deep_verb',
  'flang_verb', 'chorus_verb', 'delay_verb', 'fdn', 'zita', 'spring', 'roland_boss_reverb', 'roland_mt32_reverb', 'roland_jv_reverb',
  'golana_reverb', 'akai_s56_reverb', 'akai_eb16_reverb', 'akai_z48_reverb', 'stereo_delay', 'roland_gs_delay', 'ms2000_delay',
  'tc_2290_3tap', 'tc_2290_4tap', 'mod_delay_verb', 'telray_delay', 'decim_delay', 'space_echo', 'analog_tape', 'shimmer_delay',
  'granular_delay', 'ducking_delay', 'spectral_delay', 'iterum_delay', 'akai_s56_delay', 'akai_z48_delay', 'akai_eb16_delay',
  'akai_s2000_delay', 'stereo_phaser', 'stereo_chorus', 'stereo_flanger', 'rotary', 'dimension_d', 'auto_pan', 'bbd_chorus',
  'solina', 'ring_mod', 'roland_multi_chorus', 'roland_jv_chorus', 'ms2000_chorus_flanger', 'ms2000_ensemble', 'ms2000_phaser',
  'neuron_silver_time', 'neuron_slicer', 'kr106_chorus', 'akai_s56_mod', 'akai_eb16_mod', 'akai_z48_modulation', 'rack_amp',
  'multiband_dist', 'oversampled_dist', 'wave_shaper', 'tape_sat', 'ms2000_distortion', 're201_wdf', 'virus_saturation',
  'mood_filter', 'midas_eq', 'harmonic_reso', 'combulator', 'shelf_filter', 'roland_tone_eq', 'ms2000_eq', 'neuron_silver_filter',
  'akai_z48_tone', 'roland_dac_32k', 'vitalizer', 'fair_comp', 'noise_gate', 'akai_z48_dynamics', 'edison_imager', 'dual_pitch',
  'vintage_pitch', 'pattern_freeze', 'freq_shifter', 'vocoder', 'nimbus', 'bonsai', 'tree_monster', 'neuron_silver_freq', 'akai_z48_pitch',
  'roland_sys1m_tone_crusher', 'roland_sys1m_delay', 'roland_sys1m_reverb',
]);

const isObj = (v) => Boolean(v) && typeof v === 'object' && !Array.isArray(v);
const clamp = (v, lo, hi, fallback) => { const n = Number(v); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : fallback; };
const clampInt = (v, lo, hi, fallback) => { const n = Number(v); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, Math.trunc(n))) : fallback; };
const cleanText = (v) => String(v ?? '').replace(/"/g, '').slice(0, 31);

const emptySlot = (idx) => ({
  idx, engine: 0, algoId: 'bypass', name: '', bypass: 0, duck: 0, duckAmt: 0.6, chain: -1, mix: 1,
  p1: 0.5, p2: 0.5, p3: 0.5, p4: 0.5, p5: 0.5, p6: 0.5, p7: 0.5, p8: 0.5, p9: 0.5, p10: 0.5, p11: 0.5, p12: 0.5, mode: 0, preset: 0,
});

// Una bahia con engine o algoId desconocido se conserva tal cual y se avisa.
const cleanSlot = (raw, idx, warnings = []) => {
  if (!isObj(raw)) return emptySlot(idx);
  const engine = clampInt(raw.engine, -1, 9999, -1);
  const algoId = typeof raw.algoId === 'string' ? raw.algoId.trim() : '';
  const isEmpty = (engine === 0 && (algoId === '' || algoId === 'bypass'));
  if (isEmpty) return emptySlot(idx);
  const badEngine = !VALID_ENGINES.has(engine);
  const badAlgo = !KNOWN_ALGOS.has(algoId);
  if (badEngine || badAlgo) {
    const parts = [];
    if (badEngine) parts.push(`engine desconocido: ${String(raw.engine ?? '(vacio)')}`);
    if (badAlgo) parts.push(`algoId desconocido: ${String(raw.algoId ?? '(vacio)')}`);
    warnings.push(`fxRack: bahia ${idx + 1} (idx ${idx}): ${parts.join(', ')}; se conserva tal cual`);
    return JSON.parse(JSON.stringify(raw));
  }
  const slot = {
    idx, engine, algoId, name: cleanText(raw.name),
    bypass: raw.bypass ? 1 : 0, duck: raw.duck ? 1 : 0,
    duckAmt: clamp(raw.duckAmt, 0, 1, 0.6), chain: clampInt(raw.chain, -1, SLOT_COUNT - 1, -1), mix: clamp(raw.mix, 0, 1, 1),
    p1: clamp(raw.p1, 0, 1, 0.5), p2: clamp(raw.p2, 0, 1, 0.5), p3: clamp(raw.p3, 0, 1, 0.5), p4: clamp(raw.p4, 0, 1, 0.5),
    p5: clamp(raw.p5, 0, 1, 0.5), p6: clamp(raw.p6, 0, 1, 0.5), p7: clamp(raw.p7, 0, 1, 0.5), p8: clamp(raw.p8, 0, 1, 0.5),
    p9: clamp(raw.p9, 0, 1, 0.5), p10: clamp(raw.p10, 0, 1, 0.5), p11: clamp(raw.p11, 0, 1, 0.5), p12: clamp(raw.p12, 0, 1, 0.5),
    mode: clampInt(raw.mode, 0, 15, 0), preset: Math.max(0, clampInt(raw.preset, 0, 2147483647, 0)),
  };
  // Igual que el chasis C++: sin p1 explicito, el preset aplica y guarda sus parametros.
  if (!Object.prototype.hasOwnProperty.call(raw, 'p1')) {
    for (const [key, value] of Object.entries(fxFactoryPresetParams(engine, slot.preset))) {
      if (key === 'mode') slot.mode = clampInt(value, 0, 15, slot.mode);
      else slot[key] = clamp(value, 0, 1, slot[key] ?? 0.5);
    }
  }
  return slot;
};

// Las 8 bahias salen siempre en orden de idx 0..7. Un idx fuera de rango se ignora.
const cleanChassis = (raw, warnings = []) => {
  if (!isObj(raw) || !Array.isArray(raw.slots)) return null;
  const slots = Array.from({ length: SLOT_COUNT }, (_, i) => emptySlot(i));
  const seen = new Set();
  for (const item of raw.slots) {
    if (!isObj(item)) continue;
    const idx = item.idx;
    if (!Number.isInteger(idx) || idx < 0 || idx >= SLOT_COUNT || seen.has(idx)) continue;
    seen.add(idx);
    slots[idx] = cleanSlot(item, idx, warnings);
  }
  return {
    topology: clampInt(raw.topology, 0, 4, FX_RACK_DEFAULT_TOPOLOGY), slotCount: SLOT_COUNT,
    limiterEnabled: raw.limiterEnabled === undefined ? FX_RACK_DEFAULT_LIMITER_ENABLED : raw.limiterEnabled === true,
    limiterCeilingDb: clamp(raw.limiterCeilingDb, -12, 0, FX_RACK_DEFAULT_LIMITER_CEILING_DB), slots,
  };
};

// Primer fx_rack_io del patch: es el dueno del rack (8.5.1).
export const fxRackOwnerId = (modules = []) => {
  const list = Array.isArray(modules) ? modules : [];
  const m = list.find((x) => String(x?.moduleId ?? '').trim() === FX_RACK_MODULE_ID && typeof x?.instanceId === 'string' && x.instanceId.trim());
  return m ? m.instanceId.trim() : null;
};

/**
 * Valida y limpia fxRack contra los modulos del patch (reglas 8.5.3).
 * Devuelve el bloque listo para guardar, o null si se ignora (y se borra al guardar).
 * Los avisos se acumulan en `warnings` si se pasa una lista.
 */
export function normalizeFxRack(fxRack, modules = [], warnings = []) {
  if (!isObj(fxRack)) return null;
  const list = Array.isArray(modules) ? modules : [];
  const fxIds = list
    .filter((m) => isFxRackModuleId(m?.moduleId) && typeof m?.instanceId === 'string' && m.instanceId.trim())
    .map((m) => m.instanceId.trim());
  if (!fxIds.length) return null; // sin fx_rack_io: se ignora y se borra al guardar
  const owner = fxIds[0];
  if (fxRack.version !== FX_RACK_VERSION) { warnings.push(`fxRack ignorado: version no soportada (${String(fxRack.version)})`); return null; }
  const rawOwner = typeof fxRack.ownerInstanceId === 'string' ? fxRack.ownerInstanceId.trim() : '';
  if (!rawOwner || !list.some((m) => String(m?.instanceId ?? '').trim() === rawOwner)) {
    warnings.push(`fxRack ignorado: ownerInstanceId no existe en rack.modules (${rawOwner || '(vacio)'})`); return null;
  }
  if (!fxIds.includes(rawOwner)) { warnings.push(`fxRack ignorado: ownerInstanceId no es un fx_rack_io (${rawOwner})`); return null; }
  if (fxIds.length > 1) warnings.push(`fxRack: hay varios fx_rack_io; el dueno es el primero (${owner}) y el segundo no se conecta`);
  const chassis = cleanChassis(fxRack.chassis, warnings);
  if (!chassis) { warnings.push('fxRack ignorado: chassis no se puede leer'); return null; }
  const rawReplace = fxRack[FX_RACK_REPLACE_INTERNAL_FIELD];
  if (rawReplace !== undefined && typeof rawReplace !== 'boolean') {
    warnings.push('fxRack: replaceInternalFx no es booleano; se ignora');
  }
  // Campo opcional: solo se guarda cuando esta activo. Ausente o false = modo actual.
  return {
    version: FX_RACK_VERSION, ownerInstanceId: owner, chassis,
    ...(rawReplace === true ? { [FX_RACK_REPLACE_INTERNAL_FIELD]: true } : {}),
  };
}

// 8.5.4: todas las bahias sin efecto.
export const isFxRackEmpty = (fxRack) => {
  const slots = fxRack?.chassis?.slots;
  if (!Array.isArray(slots)) return true;
  return !slots.some((s) => isObj(s) && ((Number(s.engine) || 0) !== 0 || (s.algoId && s.algoId !== 'bypass')));
};

// 8.5.4: al quitar fx_rack_io el rack se va con el modulo. Devuelve el fxRack que queda.
export const fxRackAfterModuleRemoval = (fxRack, remainingModules) => normalizeFxRack(fxRack, remainingModules);

// Constructores del mismo formato de 8.5.1 para el estado vacio del panel (no cambian claves).
export const FX_RACK_SLOT_COUNT = SLOT_COUNT;
export const createEmptyFxRackSlot = (idx) => {
  const n = Number(idx);
  return emptySlot(Number.isFinite(n) ? Math.max(0, Math.min(SLOT_COUNT - 1, Math.trunc(n))) : 0);
};
export const createEmptyFxRack = (ownerInstanceId) => ({
  version: FX_RACK_VERSION, ownerInstanceId: String(ownerInstanceId ?? ''),
  chassis: {
    topology: FX_RACK_DEFAULT_TOPOLOGY, slotCount: SLOT_COUNT,
    limiterEnabled: FX_RACK_DEFAULT_LIMITER_ENABLED, limiterCeilingDb: FX_RACK_DEFAULT_LIMITER_CEILING_DB,
    slots: Array.from({ length: SLOT_COUNT }, (_, i) => emptySlot(i)),
  },
});
