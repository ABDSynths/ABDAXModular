// Modo opcional "sustituir efecto interno" (9.7): convierte efectos internos de una
// emulacion en bahias del chasis FX usando la tabla cerrada de 9.7.1.

import {
  FX_RACK_MODULE_ID, FX_RACK_REPLACE_INTERNAL_FIELD, FX_RACK_DEFAULT_TOPOLOGY,
  FX_RACK_DEFAULT_LIMITER_ENABLED, FX_RACK_DEFAULT_LIMITER_CEILING_DB, createEmptyFxRackSlot, normalizeFxRack,
} from './fxRackPatch.mjs';
import { FX_RACK_EQUIVALENCE_VERSION, FX_RACK_EQUIVALENCE_TABLE, FX_RACK_EQUIVALENCE_KEYS, getFxRackEquivalenceRow } from './fxRackEquivalenceTable.mjs';
import { r5 } from './fxRackEquivalenceConvertCore.mjs';
import { getFxRackEquivalenceConverter } from './fxRackEquivalenceConverters.mjs';

export { FX_RACK_EQUIVALENCE_VERSION, FX_RACK_EQUIVALENCE_TABLE, FX_RACK_EQUIVALENCE_KEYS };
export const FX_RACK_INTERNAL_REPLACEMENT_VERSION = FX_RACK_EQUIVALENCE_VERSION;

const clampIdx = (v) => {
  const n = Number(v);
  return Number.isFinite(n) ? Math.max(0, Math.min(7, Math.trunc(n))) : 0;
};

/** Devuelve una bahia (sin limpiar) para un efecto interno, o null si la clave no existe. */
export function fxRackEquivalentSlot(effectKey, params = {}, idx = 0) {
  const row = getFxRackEquivalenceRow(effectKey);
  if (!row) return null;
  const converter = getFxRackEquivalenceConverter(String(effectKey).trim());
  const over = converter ? (converter(params ?? {}) ?? {}) : {};
  const slot = {
    idx: clampIdx(idx),
    engine: Math.max(0, Math.trunc(Number(over.engine ?? row.engine) || 0)),
    algoId: String(over.algoId ?? row.algoId),
    name: '',
    bypass: over.bypass === true ? 1 : 0,
    duck: 0, duckAmt: 0.6, chain: -1,
    mix: r5(over.mix ?? row.mix),
    mode: Math.max(0, Math.min(15, Math.trunc(Number(over.mode ?? row.mode) || 0))),
    preset: Math.max(0, Math.trunc(Number(over.preset ?? row.preset) || 0)),
  };
  for (let i = 0; i < 12; i++) slot[`p${i + 1}`] = r5(over.p?.[i] ?? row.p[i]);
  return slot;
}

export const isFxRackInternalReplacementEnabled = (fxRack) => fxRack?.[FX_RACK_REPLACE_INTERNAL_FIELD] === true;

/**
 * Aplica o quita el modo opcional. Con `enabled=false` o sin efectos devuelve el
 * rack actual (sin el campo), de modo que los patches existentes no cambian.
 * `effects` es una lista de claves o `{ effect, params }`, en orden de bahia 0..7.
 */
export function fxRackWithInternalReplacement(fxRack = null, effects = [], { enabled = true, ownerInstanceId = null, warnings = [] } = {}) {
  const owner = String(ownerInstanceId ?? fxRack?.ownerInstanceId ?? '').trim();
  if (!enabled) {
    if (!fxRack || typeof fxRack !== 'object') return null;
    const rest = { ...fxRack };
    delete rest[FX_RACK_REPLACE_INTERNAL_FIELD];
    const target = owner || rest.ownerInstanceId;
    if (!target) return rest;
    const normalized = normalizeFxRack(rest, [{ instanceId: target, moduleId: FX_RACK_MODULE_ID }], warnings);
    return normalized ?? rest;
  }
  if (!owner) throw new Error('ownerInstanceId requerido para sustituir efectos internos');
  const base = fxRack?.chassis && Array.isArray(fxRack.chassis.slots) ? fxRack.chassis : null;
  const slots = Array.from({ length: 8 }, (_, i) => createEmptyFxRackSlot(i));
  const list = Array.isArray(effects) ? effects : [];
  if (list.length > 8) warnings.push('sustituir efecto interno: maximo 8 bahias; se ignoran las demas');
  list.slice(0, 8).forEach((entry, i) => {
    const key = typeof entry === 'string' ? entry : (entry?.effect ?? entry?.id ?? entry?.key);
    const params = entry && typeof entry === 'object' && !Array.isArray(entry) ? (entry.params ?? {}) : {};
    const slot = fxRackEquivalentSlot(key, params, i);
    if (!slot) { warnings.push(`sustituir efecto interno: efecto sin equivalencia (${String(key ?? '(vacio)')})`); return; }
    slots[i] = slot;
  });
  const candidate = {
    version: fxRack?.version ?? 1,
    ownerInstanceId: owner,
    [FX_RACK_REPLACE_INTERNAL_FIELD]: true,
    chassis: {
      topology: base?.topology ?? FX_RACK_DEFAULT_TOPOLOGY,
      slotCount: 8,
      limiterEnabled: base?.limiterEnabled ?? FX_RACK_DEFAULT_LIMITER_ENABLED,
      limiterCeilingDb: base?.limiterCeilingDb ?? FX_RACK_DEFAULT_LIMITER_CEILING_DB,
      slots,
    },
  };
  const normalized = normalizeFxRack(candidate, [{ instanceId: owner, moduleId: FX_RACK_MODULE_ID }], warnings);
  if (!normalized) throw new Error('fxRack invalido tras aplicar equivalencias internas');
  return normalized;
}
