// Presets y portapapeles del rack FX y de una bahia. Formato propio de preset, separado del
// patch: el patch sigue guardando fxRack con la forma de 8.5.1 sin claves nuevas.
import { FX_RACK_SLOT_COUNT, FX_RACK_DEFAULT_TOPOLOGY, createEmptyFxRackSlot, normalizeFxRack } from '../io/fxRackPatch.mjs';
import { fxRackForOwner } from './fxRackDockModel.mjs';

export const FX_RACK_PRESET_FORMAT = 'abdm-fxrack-preset';
export const FX_RACK_PRESET_VERSION = 1;
const FAKE_OWNER = [{ instanceId: 'fx_preset_owner', moduleId: 'fx_rack_io' }];
const clone = (v) => JSON.parse(JSON.stringify(v));
const clampInt = (v, lo, hi, fb) => { const n = Number(v); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, Math.trunc(n))) : fb; };

/** Limpia un chasis completo con las reglas de fxRack (8.5.3). `null` si no se puede leer. */
export const cleanFxRackChassis = (chassis) => {
  const res = normalizeFxRack({ version: 1, ownerInstanceId: 'fx_preset_owner', chassis }, FAKE_OWNER, []);
  return res?.chassis ? clone(res.chassis) : null;
};

/** Limpia una bahia; `idx` se ignora y se coloca en 0 para que el preset sea portable. */
export const cleanFxBaySlot = (slot) => {
  const res = normalizeFxRack({ version: 1, ownerInstanceId: 'fx_preset_owner', chassis: { slots: [{ ...(slot ?? {}), idx: 0 }] } }, FAKE_OWNER, []);
  return res?.chassis?.slots?.[0] ? clone(res.chassis.slots[0]) : null;
};

const presetEnvelope = (kind, name, createdAt) => ({
  format: FX_RACK_PRESET_FORMAT, version: FX_RACK_PRESET_VERSION, kind,
  name: String(name ?? ''), createdAt: createdAt ?? new Date().toISOString(),
});

/** JSON de preset de rack completo (8 bahias, topologia y limitador). */
export function buildFxRackPreset({ name = '', chassis, createdAt } = {}) {
  const clean = cleanFxRackChassis(chassis);
  if (!clean) return null;
  return `${JSON.stringify({ ...presetEnvelope('rack', name, createdAt), chassis: clean }, null, 2)}\n`;
}

/** JSON de preset de una bahia. */
export function buildFxBayPreset({ name = '', slot, createdAt } = {}) {
  const clean = cleanFxBaySlot(slot);
  if (!clean) return null;
  return `${JSON.stringify({ ...presetEnvelope('bay', name, createdAt), slot: clean }, null, 2)}\n`;
}

/** Valida el JSON de un preset de rack o de bahia. Devuelve `{ ok, preset }` o `{ ok:false, reason, detail }`. */
export function parseFxRackPreset(jsonText) {
  let parsed;
  try {
    parsed = JSON.parse(jsonText);
  } catch (err) {
    return { ok: false, reason: 'invalid', detail: `JSON: ${err.message}` };
  }
  if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) return { ok: false, reason: 'invalid', detail: 'objeto JSON' };
  if (parsed.format !== FX_RACK_PRESET_FORMAT) return { ok: false, reason: 'invalid', detail: `format ${String(parsed.format)}` };
  if (parsed.version !== FX_RACK_PRESET_VERSION) return { ok: false, reason: 'invalid', detail: `version ${String(parsed.version)}` };
  if (parsed.kind === 'rack') {
    const chassis = cleanFxRackChassis(parsed.chassis);
    if (!chassis) return { ok: false, reason: 'invalid', detail: 'chassis' };
    return { ok: true, preset: { kind: 'rack', name: String(parsed.name ?? ''), chassis } };
  }
  if (parsed.kind === 'bay') {
    const slot = cleanFxBaySlot(parsed.slot);
    if (!slot) return { ok: false, reason: 'invalid', detail: 'slot' };
    return { ok: true, preset: { kind: 'bay', name: String(parsed.name ?? ''), slot } };
  }
  return { ok: false, reason: 'invalid', detail: `kind ${String(parsed.kind)}` };
}

/** Sustituye el chasis del rack actual por el de un preset/copia. Conserva el dueno. */
export function fxRackWithRackPreset(fxRack, ownerId, chassis, { keepTopology = false } = {}) {
  if (!ownerId) return null;
  const clean = cleanFxRackChassis(chassis);
  if (!clean) return null;
  const base = fxRackForOwner(fxRack, ownerId);
  const currentTopology = clampInt(base.chassis?.topology, 0, 4, FX_RACK_DEFAULT_TOPOLOGY);
  base.version = 1;
  base.ownerInstanceId = ownerId;
  base.chassis = clean;
  if (keepTopology) base.chassis.topology = currentTopology;
  return base;
}

/** Sustituye una bahia del rack actual por una bahia de preset/copia. Conserva el dueno y el resto. */
export function fxRackWithBayPreset(fxRack, ownerId, bayIdx, slot) {
  if (!ownerId || !Number.isInteger(bayIdx) || bayIdx < 0 || bayIdx >= FX_RACK_SLOT_COUNT) return null;
  const clean = cleanFxBaySlot(slot);
  if (!clean) return null;
  const base = fxRackForOwner(fxRack, ownerId);
  base.chassis.slots[bayIdx] = { ...clean, idx: bayIdx };
  return base;
}

/** Bahia del fxRack actual; si no existe, una bahia vacia valida. */
export const fxRackBaySlot = (fxRack, bayIdx) => {
  const found = (fxRack?.chassis?.slots ?? []).find((s) => s?.idx === bayIdx);
  return found ? clone(found) : createEmptyFxRackSlot(bayIdx);
};

/** Una bahia sin efecto no se copia ni se guarda como preset. */
export const isFxBaySlotEmpty = (slot) => !slot || (!Number(slot.engine) && (!slot.algoId || slot.algoId === 'bypass'));
