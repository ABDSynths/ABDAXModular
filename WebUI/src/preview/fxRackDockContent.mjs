// Faceplate de efecto de una bahia del rack FX (ABDShared/FxFaceplateModal) contra el estado fxRack.
import { FxFaceplateModal, getFxDescriptor } from '@abdsynths/shared/components';
import { createEmptyFxRackSlot } from '../io/fxRackPatch.mjs';
import { fxRackOwnerIdOf, fxRackWithSlotFields, fxRackWithSlotParam, fxSlotParamField } from './fxRackDockModel.mjs';
import { fxRackWithFactoryPreset } from './fxRackFactoryPresets.mjs';

const clamp = (v, lo, hi, fb) => { const n = Number(v); return Number.isFinite(n) ? Math.min(hi, Math.max(lo, n)) : fb; };
const clampInt = (v, lo, hi, fb) => Math.trunc(clamp(v, lo, hi, fb));

/** Puente del faceplate de una bahia: lee el slot y escribe sus parametros en el fxRack. */
export function createFxRackFaceplateBridge({ getModules, getFxRack, onChange, bayIdx }) {
  const readSlot = () => {
    const ownerId = fxRackOwnerIdOf(getModules());
    const list = getFxRack()?.chassis?.slots;
    const slot = Array.isArray(list) ? list.find((s) => s?.idx === bayIdx) : null;
    return { ownerId, slot: slot || createEmptyFxRackSlot(bayIdx) };
  };
  const desc = getFxDescriptor(readSlot().slot.algoId);
  const write = (label, mutator) => {
    const { ownerId } = readSlot();
    onChange(label, mutator(ownerId));
  };
  const readValue = (key, slot = readSlot().slot) => {
    const field = fxSlotParamField(slot.engine, key);
    if (field === 'mix') return clamp(slot.mix, 0, 1, 1);
    if (field === 'mode') return clampInt(slot.mode, 0, 15, 0);
    if (field) return clamp(slot[field], 0, 1, 0.5);
    return undefined;
  };
  return {
    getDescriptor: () => desc,
    getSampleRate: () => 48000,
    getState: () => {
      const { slot } = readSlot();
      const state = {};
      for (const p of desc.params || []) state[p.key] = readValue(p.key, slot);
      state.mix = readValue('mix', slot);
      return state;
    },
    getParam: (key) => readValue(key),
    setParam: (key, value) => {
      const field = fxSlotParamField(readSlot().slot.engine, key);
      if (field) {
        write(`fxrack ${field} ${bayIdx}`, (ownerId) => fxRackWithSlotParam(getFxRack(), ownerId, bayIdx, field, value));
      }
    },
    beginGesture: () => {},
    endGesture: () => {},
    isBypassed: () => Boolean(readSlot().slot.bypass),
    setBypass: (bypass) => write(`fxrack bypass ${bayIdx}`, (ownerId) => fxRackWithSlotFields(getFxRack(), ownerId, bayIdx, { bypass: Boolean(bypass) })),
    getDucking: () => {
      const { slot } = readSlot();
      return { enabled: Boolean(slot.duck), amount: clamp(slot.duckAmt, 0, 1, 0.6) };
    },
    setDucking: (enabled, amount) => write(`fxrack duck ${bayIdx}`, (ownerId) => fxRackWithSlotFields(getFxRack(), ownerId, bayIdx, { duck: Boolean(enabled), duckAmt: amount })),
    getPresets: () => desc.presets || [],
    getPresetIndex: () => Number(readSlot().slot.preset || 0),
    getPresetName: () => (desc.presets || [])[Number(readSlot().slot.preset || 0)] || '',
    loadPreset: (idx) => write(`fxrack preset ${bayIdx}`, (ownerId) => fxRackWithFactoryPreset(getFxRack(), ownerId, bayIdx, idx)),
    setCustomName: (name) => write(`fxrack nombre ${bayIdx}`, (ownerId) => fxRackWithSlotFields(getFxRack(), ownerId, bayIdx, { name })),
    dispose: () => {},
  };
}

export function createFxRackEffectFaceplates({ getModules, getFxRack, onChange, getLocale }) {
  let modal = null;
  let activeBridge = null;

  return {
    open(bayIdx) {
      const ownerId = fxRackOwnerIdOf(getModules());
      const list = getFxRack()?.chassis?.slots;
      const slot = Array.isArray(list) ? list.find((s) => s?.idx === bayIdx) : null;
      if (!ownerId || !slot?.engine || !slot?.algoId || slot.algoId === 'bypass') return;
      activeBridge = createFxRackFaceplateBridge({ getModules, getFxRack, onChange, bayIdx });
      modal ||= new FxFaceplateModal({ locale: getLocale() === 'en' ? 'en' : 'es' });
      modal.open(bayIdx, slot.algoId, slot.name || '', activeBridge);
    },
    close() { modal?.close(); activeBridge = null; },
    destroy() { modal?.destroy(); modal = null; activeBridge = null; },
  };
}
