// ABDAXModular — acciones de edicion por modulo: init, randomize, duplicar y presets.
// Logica de negocio pura (sin DOM, audio ni historial) para que preview y UI la compartan.
import { isFxRackModuleId } from '../io/fxRackPatch.mjs';
import { MODULE_PRESET_FORMAT, MODULE_PRESET_VERSION, validateModulePreset, loadModulePreset, saveModulePreset } from './modulePresetActions.mjs';

export { MODULE_PRESET_FORMAT, MODULE_PRESET_VERSION, validateModulePreset, loadModulePreset, saveModulePreset };

const clampRange = (value, min, max) => Math.max(Number(min), Math.min(Number(max), value));

const isParamMap = (params) => Boolean(params) && typeof params === 'object' && !Array.isArray(params);

const paramsOf = (spec) => (isParamMap(spec?.params) ? spec.params : null);

const pickDiscrete = (def) => {
  if (!Array.isArray(def.options) || def.options.length === 0) return def.default;
  return def.options[Math.floor(Math.random() * def.options.length)];
};

const randomParamValue = (def) => {
  if (Array.isArray(def.options)) return pickDiscrete(def);
  if (!Number.isFinite(def.min) || !Number.isFinite(def.max)) return def.default;
  const span = Math.max(0, Number(def.max) - Number(def.min));
  const step = Number(def.step);
  const value = Number.isFinite(step) && step > 0
    ? Number(def.min) + Math.round(Math.random() * (span / step)) * step
    : Number(def.min) + Math.random() * span;
  return clampRange(value, def.min, def.max);
};

/**
 * Aleatorizadores propios por moduleId: reciben (inst, paramId, def) y devuelven el valor o
 * `undefined` para usar el aleatorizador generico. Punto de extension sin duplicar logica.
 */
export const moduleRandomizers = new Map();

export function randomizeModuleInstance(inst, specsById) {
  const params = paramsOf(specsById?.get(inst.moduleId));
  if (!params) return false;
  const custom = moduleRandomizers.get(inst.moduleId);
  for (const [pid, def] of Object.entries(params)) {
    inst.params[pid] = custom?.(inst, pid, def) ?? randomParamValue(def);
  }
  return true;
}

export function randomizeModule(instanceId, allModules, specsById) {
  const inst = allModules.find((m) => m.instanceId === instanceId);
  if (!inst || !randomizeModuleInstance(inst, specsById)) return null;
  return inst;
}

export function initModule(instanceId, allModules, specsById) {
  const inst = allModules.find((m) => m.instanceId === instanceId);
  const params = paramsOf(specsById?.get(inst?.moduleId));
  if (!inst || !params) return null;
  for (const [pid, def] of Object.entries(params)) inst.params[pid] = def.default;
  return inst;
}

export function duplicateModule(instanceId, allModules, specsById) {
  const src = allModules.find((m) => m.instanceId === instanceId);
  if (isFxRackModuleId(src?.moduleId)) return null; // un solo fx_rack_io por patch
  const spec = specsById?.get(src?.moduleId);
  if (!src || !spec) return null;
  const base = spec.id || src.moduleId;
  const used = new Set(allModules.map((m) => m.instanceId));
  let n = 1;
  while (used.has(`${base}_${n}`)) n += 1;
  const clone = {
    instanceId: `${base}_${n}`,
    moduleId: src.moduleId,
    skin: src.skin ?? 'inherit',
    lockCustomSkin: Boolean(src.lockCustomSkin),
    params: { ...(src.params ?? {}) },
    hp: spec.metadata?.rack?.hp ?? 8,
    pinned: Boolean(src.pinned),
  };
  allModules.push(clone);
  return clone;
}

/**
 * Clona el modulo y replica cada cable de entrada (`to.instance === instanceId`) al puerto
 * equivalente del clon conservando el mismo origen. Los normalled (implicitos) no se replican.
 * Devuelve `{ clone, cables }` con los cables a crear, o `null` si el modulo no existe.
 */
export function duplicateModuleWithInputCables(instanceId, allModules, specsById, cables = []) {
  const clone = duplicateModule(instanceId, allModules, specsById);
  if (!clone) return null;
  const mirrored = (Array.isArray(cables) ? cables : [])
    .filter((c) => c?.to?.instance === instanceId && c?.from?.instance && !c.normalled)
    .map((c) => ({
      from: { instance: c.from.instance, port: c.from.port },
      to: { instance: clone.instanceId, port: c.to.port },
      color: c.color ?? null,
    }));
  return { clone, cables: mirrored };
}

// Bypass total del rack FX: alterna el parametro `bypass` del dueno fx_rack_io.
// El parametro ya existe en el patch; no se anade ninguna clave al formato.
export function toggleFxRackBypassModule(allModules = []) {
  const owner = allModules.find((m) => isFxRackModuleId(m?.moduleId));
  if (!owner) return null;
  const bypass = Number(owner.params?.bypass) >= 0.5 ? 0 : 1;
  owner.params = { ...(owner.params ?? {}), bypass };
  return { owner, bypass };
}

/** Modulos que sobreviven a un borrado en lote, conservando orden y referencias. */
export function withoutModules(allModules = [], ids = []) {
  const doomed = new Set(ids);
  return allModules.filter((inst) => !doomed.has(inst.instanceId));
}

/** Ids de los cables que tocan alguno de los modulos del lote (`from` o `to`). */
export function cableIdsTouching(cables = [], ids = []) {
  const doomed = new Set(ids);
  return cables
    .filter((cable) => doomed.has(cable?.from?.instance) || doomed.has(cable?.to?.instance))
    .map((cable) => cable.id);
}

/** Ids unicos de los cables a borrar: los elegidos mas los que tocan algun modulo del lote. */
export function cablesToDelete(allCables = [], { modules = [], cables = [] } = {}) {
  return [...new Set([...cables, ...cableIdsTouching(allCables, modules)])];
}

/** Clona el lote en orden reutilizando `duplicateModule`; devuelve solo los clones creados. */
export function duplicateModules(ids = [], allModules, specsById) {
  return ids.map((id) => duplicateModule(id, allModules, specsById)).filter(Boolean);
}

export function toggleModuleBypass(instanceId, allModules) {
  const inst = allModules.find((m) => m.instanceId === instanceId);
  if (!inst) return null;
  inst.bypassed = !inst.bypassed;
  return inst;
}
export function toggleModulesBypass(ids = [], allModules) {
  const targets = ids.map((id) => allModules.find((m) => m.instanceId === id)).filter(Boolean);
  if (!targets.length) return null;
  const next = !targets.every((m) => Boolean(m.bypassed));
  for (const m of targets) m.bypassed = next;
  return targets;
}
