export const MODULE_PRESET_FORMAT = 'abdm-module-preset';
export const MODULE_PRESET_VERSION = 1;

const isParamMap = (params) => Boolean(params) && typeof params === 'object' && !Array.isArray(params);
const paramsOf = (spec) => (isParamMap(spec?.params) ? spec.params : null);
const PRESET_FIELDS = new Set(['format', 'version', 'moduleId', 'params', 'name', 'createdAt']);

/** Valida el JSON de un preset de modulo. Devuelve `{ ok: true, preset }` o `{ ok: false, reason, detail }`. */
export const validateModulePreset = (jsonText) => {
  let parsed;
  try {
    parsed = JSON.parse(jsonText);
  } catch (err) {
    return { ok: false, reason: 'invalid', detail: `JSON: ${err.message}` };
  }
  if (!parsed || typeof parsed !== 'object' || Array.isArray(parsed)) {
    return { ok: false, reason: 'invalid', detail: 'objeto JSON' };
  }
  if (parsed.format !== MODULE_PRESET_FORMAT) {
    return { ok: false, reason: 'invalid', detail: `format ${String(parsed.format)}` };
  }
  if (parsed.version !== MODULE_PRESET_VERSION) {
    return { ok: false, reason: 'invalid', detail: `version ${String(parsed.version)}` };
  }
  if (typeof parsed.moduleId !== 'string' || !parsed.moduleId.trim()) {
    return { ok: false, reason: 'invalid', detail: 'moduleId' };
  }
  if (!isParamMap(parsed.params)) {
    return { ok: false, reason: 'invalid', detail: 'params' };
  }
  const unknown = Object.keys(parsed).filter((key) => !PRESET_FIELDS.has(key));
  if (unknown.length) return { ok: false, reason: 'invalid', detail: `campo ${unknown[0]}` };
  return { ok: true, preset: parsed };
};

/**
 * Aplica un preset a una instancia concreta. Solo escribe los parametros que la spec declara y
 * completa con los valores por defecto los que falten; si el preset viene de otro modulo no toca nada.
 */
export function loadModulePreset(instanceId, allModules, specsById, jsonText) {
  const res = validateModulePreset(jsonText);
  if (!res.ok) return res;
  const { preset } = res;
  const target = allModules.find((m) => m.instanceId === instanceId);
  if (!target) return { ok: false, reason: 'unknownInstance', instanceId };
  if (preset.moduleId !== target.moduleId) {
    return { ok: false, reason: 'wrongModule', from: preset.moduleId, to: target.moduleId };
  }
  const defs = paramsOf(specsById?.get(target.moduleId));
  if (!defs) return { ok: false, reason: 'unknownModule', moduleId: target.moduleId };
  const params = {};
  for (const [pid, def] of Object.entries(defs)) {
    const raw = preset.params[pid];
    if (raw === undefined) params[pid] = def.default;
    else if (Array.isArray(def.options)) params[pid] = raw;
    else params[pid] = Number.isFinite(Number(raw)) ? Number(raw) : def.default;
  }
  target.params = params;
  return { ok: true, instanceId: target.instanceId, moduleId: target.moduleId };
}

export function saveModulePreset(instanceId, allModules) {
  const target = allModules.find((m) => m.instanceId === instanceId);
  if (!target) return null;
  return JSON.stringify({ format: MODULE_PRESET_FORMAT, version: MODULE_PRESET_VERSION, moduleId: target.moduleId, params: { ...(target.params ?? {}) } }, null, 2) + '\n';
}
