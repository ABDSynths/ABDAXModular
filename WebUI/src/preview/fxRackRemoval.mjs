// Borrado de fx_rack_io y su fxRack en una sola accion (ABDShared 8.5.4).
import { isFxRackEmpty, fxRackAfterModuleRemoval } from '../io/fxRackPatch.mjs';

/** Decide si quitar estos modulos borra el rack y si hay que confirmarlo. */
export function planFxRackRemoval(fxRack, modules, removeIds = []) {
  const ids = new Set(removeIds);
  const remaining = (modules ?? []).filter((m) => !ids.has(m.instanceId));
  const next = fxRackAfterModuleRemoval(fxRack, remaining);
  const rackRemoved = Boolean(fxRack) && next == null;
  return { nextFxRack: next ?? null, rackRemoved, needsConfirm: rackRemoved && !isFxRackEmpty(fxRack) };
}
