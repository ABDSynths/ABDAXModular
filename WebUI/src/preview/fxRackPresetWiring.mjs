import { t } from '../i18n/abdmI18n.mjs';
import { createEmptyFxRack, fxRackOwnerId } from '../io/fxRackPatch.mjs';
import { isFxRackMultibus } from './fxRackDockModel.mjs';
import {
  buildFxBayPreset, buildFxRackPreset, fxRackBaySlot, fxRackWithBayPreset, fxRackWithRackPreset,
  isFxBaySlotEmpty, parseFxRackPreset,
} from './fxRackPresetModel.mjs';

export function createFxRackPresetHandlers({
  allModules, notify, getPatchName, getFxRack, commitFxRack, writePreset, openStoredPreset,
}) {
  let fxClipboard = null;
  const fxOwner = () => fxRackOwnerId(allModules);
  const fxChassis = (owner) => getFxRack?.()?.chassis ?? createEmptyFxRack(owner).chassis;
  const needFxOwner = () => {
    if (fxOwner()) return fxOwner();
    notify?.(t('ctx.fxRackNoOwner'), 'warning');
    return null;
  };
  const invalidFxPreset = (res) => notify?.(t('ctx.presetInvalid', { reason: res?.detail ?? res?.reason ?? '' }), 'error');

  return {
    onSaveFxRackPreset: () => {
      const owner = needFxOwner(); if (!owner) return null;
      const name = `${getPatchName?.() || 'patch'}-fxrack`;
      const json = buildFxRackPreset({ name, chassis: fxChassis(owner) });
      if (!json) return notify?.(t('ctx.presetInvalid', { reason: 'chassis' }), 'error');
      return writePreset('fxrack', name, json);
    },
    onLoadFxRackPreset: () => openStoredPreset('fxrack', (fileName, text) => {
      const owner = needFxOwner(); if (!owner) return;
      const res = parseFxRackPreset(text);
      if (!res.ok) return invalidFxPreset(res);
      if (res.preset.kind !== 'rack') return notify?.(t('ctx.fxPasteWrongKind', { kind: 'rack' }), 'warning');
      const next = fxRackWithRackPreset(getFxRack?.(), owner, res.preset.chassis, { keepTopology: isFxRackMultibus(allModules) });
      if (!next) return invalidFxPreset({ detail: 'chassis' });
      commitFxRack?.('preset rack fx', next);
      return notify?.(t('ctx.presetLoaded', { file: fileName }), 'success');
    }),
    onSaveFxBayPreset: (bayIdx) => {
      const owner = needFxOwner(); if (!owner) return null;
      const slot = fxRackBaySlot(getFxRack?.(), bayIdx);
      if (isFxBaySlotEmpty(slot)) return notify?.(t('ctx.fxBayEmptyCopy', { bay: bayIdx + 1 }), 'warning');
      const name = `${getPatchName?.() || 'patch'}-b${bayIdx + 1}`;
      const json = buildFxBayPreset({ name, slot });
      if (!json) return notify?.(t('ctx.presetInvalid', { reason: 'slot' }), 'error');
      return writePreset('fxbay', name, json);
    },
    onLoadFxBayPreset: (bayIdx) => openStoredPreset('fxbay', (fileName, text) => {
      const owner = needFxOwner(); if (!owner) return;
      const res = parseFxRackPreset(text);
      if (!res.ok) return invalidFxPreset(res);
      if (res.preset.kind !== 'bay') return notify?.(t('ctx.fxPasteWrongKind', { kind: 'bay' }), 'warning');
      const next = fxRackWithBayPreset(getFxRack?.(), owner, bayIdx, res.preset.slot);
      if (!next) return invalidFxPreset({ detail: 'slot' });
      commitFxRack?.(`preset bahia fx ${bayIdx + 1}`, next);
      return notify?.(t('ctx.presetLoaded', { file: fileName }), 'success');
    }),
    onCopyFxRack: () => {
      const owner = needFxOwner(); if (!owner) return null;
      const text = buildFxRackPreset({ name: getPatchName?.() || 'fxrack', chassis: fxChassis(owner) });
      if (!text) return notify?.(t('ctx.presetInvalid', { reason: 'chassis' }), 'error');
      fxClipboard = text;
      return notify?.(t('ctx.fxRackCopyDone'), 'success');
    },
    onPasteFxRack: () => {
      const owner = needFxOwner(); if (!owner) return null;
      if (!fxClipboard) return notify?.(t('ctx.fxClipboardEmpty'), 'warning');
      const res = parseFxRackPreset(fxClipboard);
      if (!res.ok) return invalidFxPreset(res);
      if (res.preset.kind !== 'rack') return notify?.(t('ctx.fxPasteWrongKind', { kind: 'rack' }), 'warning');
      const next = fxRackWithRackPreset(getFxRack?.(), owner, res.preset.chassis, { keepTopology: isFxRackMultibus(allModules) });
      if (!next) return invalidFxPreset({ detail: 'chassis' });
      commitFxRack?.('pegar rack fx', next);
      return notify?.(t('ctx.fxRackPasteDone'), 'success');
    },
    onCopyFxBay: (bayIdx) => {
      const owner = needFxOwner(); if (!owner) return null;
      const slot = fxRackBaySlot(getFxRack?.(), bayIdx);
      if (isFxBaySlotEmpty(slot)) return notify?.(t('ctx.fxBayEmptyCopy', { bay: bayIdx + 1 }), 'warning');
      const text = buildFxBayPreset({ name: `${getPatchName?.() || 'patch'}-b${bayIdx + 1}`, slot });
      if (!text) return notify?.(t('ctx.presetInvalid', { reason: 'slot' }), 'error');
      fxClipboard = text;
      return notify?.(t('ctx.fxBayCopyDone', { bay: bayIdx + 1 }), 'success');
    },
    onPasteFxBay: (bayIdx) => {
      const owner = needFxOwner(); if (!owner) return null;
      if (!fxClipboard) return notify?.(t('ctx.fxClipboardEmpty'), 'warning');
      const res = parseFxRackPreset(fxClipboard);
      if (!res.ok) return invalidFxPreset(res);
      if (res.preset.kind !== 'bay') return notify?.(t('ctx.fxPasteWrongKind', { kind: 'bay' }), 'warning');
      const next = fxRackWithBayPreset(getFxRack?.(), owner, bayIdx, res.preset.slot);
      if (!next) return invalidFxPreset({ detail: 'slot' });
      commitFxRack?.(`pegar bahia fx ${bayIdx + 1}`, next);
      return notify?.(t('ctx.fxBayPasteDone', { bay: bayIdx + 1 }), 'success');
    },
  };
}
