// Parametros de los presets de fabrica por motor, espejo de PolymorphicFxChassis::applyPresetToSlot.
// Se aplican a los campos existentes del slot (p1..p12, mode, preset); el formato del patch no cambia.
import { FX_RACK_SLOT_COUNT } from '../io/fxRackPatch.mjs';
import { fxFactoryPresetParams } from '../io/fxFactoryPresets.mjs';
import { fxRackWithSlotFields } from './fxRackDockModel.mjs';

export { fxFactoryPresetParams };

const rawIdx = (v) => { const n = Number(v); return Number.isFinite(n) ? Math.max(0, Math.trunc(n)) : 0; };

/** Aplica un preset de fabrica a la bahia: guarda el indice y sus parametros en el slot. */
export function fxRackWithFactoryPreset(fxRack, ownerId, bayIdx, presetIdx) {
  if (!ownerId || !Number.isInteger(bayIdx) || bayIdx < 0 || bayIdx >= FX_RACK_SLOT_COUNT) return null;
  const slot = (fxRack?.chassis?.slots ?? []).find((s) => s?.idx === bayIdx);
  const preset = rawIdx(presetIdx);
  return fxRackWithSlotFields(fxRack, ownerId, bayIdx, { preset, ...fxFactoryPresetParams(slot?.engine, preset) });
}
