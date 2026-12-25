import { t } from '../i18n/abdmI18n.mjs';
import { hasFxRackModule, isFxRackModuleId } from '../io/fxRackPatch.mjs';

// Formato de un fichero: manda la extension y, si no la hay, el contenido.
export function detectDropFormat(name, text = '') {
  const lower = String(name ?? '').toLowerCase();
  if (lower.endsWith('.abdmodbank')) return 'bank';
  if (lower.endsWith('.abdmod')) return 'abdmod';
  if (lower.endsWith('.axp') || lower.endsWith('.axs')) return 'axp';
  if (lower.endsWith('.pd')) return 'pd';
  if (lower.endsWith('.pch')) return 'pch';
  const head = String(text ?? '').slice(0, 4000);
  if (/^\s*#N\s+canvas\b/i.test(head)) return 'pd';
  if (/\[ModuleDump\]/i.test(head)) return 'pch';
  if (/^\s*<(patch|axolotl)/i.test(head)) return 'axp';
  if (/"format"\s*:\s*"abdmodbank"/.test(head)) return 'bank';
  if (/"format"\s*:\s*"abdmod"/.test(head)) return 'abdmod';
  return '';
}

/**
 * Suma un patch al estado actual: instancias renombradas sin colision (m_vco -> m_vco_2) y cables
 * reetiquetados hacia las instancias nuevas. Metadata y macros del rack actual se conservan.
 */
export function mergeRackAppend(current, incoming) {
  const used = new Set((current?.rack?.modules ?? []).map((m) => m.instanceId));
  const remap = new Map();
  // Un solo fx_rack_io por patch: si el rack actual ya tiene uno, el del patch sumado no entra;
  // si no tiene, entra solo el primero. Los cables hacia los descartados se van con ellos.
  const currentFx = hasFxRackModule(current?.rack?.modules);
  let incomingFxTaken = currentFx;
  const skippedFx = new Set();
  const modules = (incoming?.rack?.modules ?? []).flatMap((m) => {
    const base = String(m.instanceId ?? m.moduleId);
    if (isFxRackModuleId(m.moduleId)) {
      if (incomingFxTaken) { skippedFx.add(base); if (m.instanceId) skippedFx.add(String(m.instanceId)); return []; }
      incomingFxTaken = true;
    }
    let id = base;
    if (used.has(id)) {
      let n = 2;
      while (used.has(`${base}_${n}`)) n += 1;
      id = `${base}_${n}`;
    }
    used.add(id);
    remap.set(base, id);
    return [{ ...m, instanceId: id }];
  });
  const taken = new Set((current?.cables ?? []).map((c) => c.id));
  const cables = (incoming?.cables ?? []).filter((cable) => !skippedFx.has(String(cable?.from?.instance)) && !skippedFx.has(String(cable?.to?.instance))).map((cable, index) => {
    let id = `ca${index + 1}`;
    while (taken.has(id)) id = `${id}x`;
    taken.add(id);
    const move = (end) => ({ ...end, instance: remap.get(end?.instance) ?? end?.instance });
    return { ...cable, id, from: move(cable.from), to: move(cable.to) };
  });
  const incomingFx = incoming?.fxRack;
  const remappedFx = incomingFx && remap.has(incomingFx.ownerInstanceId) ? { ...JSON.parse(JSON.stringify(incomingFx)), ownerInstanceId: remap.get(incomingFx.ownerInstanceId) } : null;
  const fxRack = current?.fxRack ?? (currentFx ? null : remappedFx); // el dueno actual del rack manda
  return {
    ...(current ?? {}),
    rack: { ...(current?.rack ?? {}), modules: [...(current?.rack?.modules ?? []), ...modules] },
    cables: [...(current?.cables ?? []), ...cables],
    ...(fxRack ? { fxRack } : {}),
  };
}

/** Carga un patch validado: aplica (o suma, con mode append), apila en el historial y avisa. */
export function createPatchLoader({ parse, specsById, applySnapshot, history, snapshot, notices, onLoaded } = {}) {
  return (rawText, opts = {}) => {
    const res = parse(rawText, specsById);
    if (!res.ok) {
      // El drop pasa `report:false`: el pipeline avisa con el nombre del fichero y no dos veces.
      if (opts.report !== false) notices?.reportLoadFailure(opts.fileName ?? 'patch', res.errors ?? []);
      return res;
    }
    const fileName = opts.fileName ?? res.patch?.metadata?.name ?? 'patch';
    const warnLoaded = () => { if (res.warnings?.length) notices?.push?.({ severity: 'warning', message: t('rack.openWithWarnings', { n: res.warnings.length }), details: res.warnings }); };
    if (opts.mode === 'append' && typeof applySnapshot === 'function' && typeof snapshot === 'function') {
      const before = snapshot();
      const currentFx = hasFxRackModule(before?.rack?.modules);
      const incomingFxCount = (res.patch?.rack?.modules ?? []).filter((m) => isFxRackModuleId(m?.moduleId)).length;
      applySnapshot(mergeRackAppend(before, res.patch));
      if (incomingFxCount > (currentFx ? 0 : 1)) notices?.push?.({ severity: 'warning', message: t('fxRack.singleOnly') });
      warnLoaded();
      history?.push?.(snapshot(), `append ${fileName}`, { nowMs: Date.now() });
      onLoaded?.(res.patch, fileName, 'append');
      return res;
    }
    applySnapshot(res.patch);
    warnLoaded();
    const surfaces = globalThis.window?.__abdmSurfaces;
    for (const [k, s] of Object.entries(res.patch.surfaces || {})) surfaces?.[k]?.importState?.(s);
    if (!res.patch.surfaces?.deck) surfaces?.deck?.importState?.(null);
    // Un drop/abrir es reversible: se apila en vez de reiniciar la linea base del historial.
    history?.push?.(snapshot(), `drop ${fileName}`, { nowMs: Date.now() });
    onLoaded?.(res.patch, fileName);
    return res;
  };
}
