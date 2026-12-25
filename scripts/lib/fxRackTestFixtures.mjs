// Fixtures compartidos de las pruebas del rack FX.
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalog } from '../export/resolveExportGraph.mjs';

export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
export const catalog = loadCatalog(path.join(root, 'specs', 'modules'));
export const modules = [{ instanceId: 'fx1', moduleId: 'fx_rack_io' }];
export const p12 = (slot) => Array.from({ length: 12 }, (_, i) => slot[`p${i + 1}`]);
export const emptySlot = (idx, extra = {}) => ({
  idx, engine: 0, algoId: 'bypass', name: '', bypass: 0, duck: 0, duckAmt: 0.6, chain: -1, mix: 1,
  p1: 0.5, p2: 0.5, p3: 0.5, p4: 0.5, p5: 0.5, p6: 0.5, p7: 0.5, p8: 0.5, p9: 0.5, p10: 0.5, p11: 0.5, p12: 0.5, mode: 0, preset: 0, ...extra,
});
export const rackRaw = (extra = {}) => ({
  version: 1, ownerInstanceId: 'fx1',
  chassis: {
    topology: 2, slotCount: 8, limiterEnabled: true, limiterCeilingDb: -1,
    slots: Array.from({ length: 8 }, (_, i) => emptySlot(i, i === 0 ? { engine: 1, algoId: 'zita', p1: 0.25, mix: 0.4 } : {})),
  },
  ...extra,
});
