import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { createEmptyFxRack, createEmptyFxRackSlot } from '../../WebUI/src/io/fxRackPatch.mjs';
import { parseAndValidateAbdmod } from '../../WebUI/src/io/patchSerializer.mjs';
import { renderPatchToWav } from '../../WebUI/src/io/offlineBounce.mjs';
import { decodeWavHeaderAndSamples } from '../../WebUI/src/io/wavCodec.mjs';
import { loadCatalog, readPatch } from '../export/resolveExportGraph.mjs';

export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
export const catalog = loadCatalog(path.join(root, 'specs', 'modules'));
const fixture = readPatch(path.join(root, 'specs', 'fixtures', 'classic_mono_bass.abdmod'));
const modules = [...fixture.rack.modules, { instanceId: 'fx1', moduleId: 'fx_rack_io', params: { mode: 0, dry: 1, bypass: 0 } }];
const cables = fixture.cables.filter((c) => c.id !== 'c09' && c.id !== 'c10').concat([
  { id: 'c09', from: { instance: 'm_vu', port: 'thru' }, to: { instance: 'fx1', port: 'in_l' }, normalled: false },
  { id: 'c10', from: { instance: 'm_vu', port: 'thru' }, to: { instance: 'fx1', port: 'in_r' }, normalled: false },
  { id: 'c11', from: { instance: 'fx1', port: 'out_l' }, to: { instance: 'm_out', port: 'in_l' }, normalled: false },
  { id: 'c12', from: { instance: 'fx1', port: 'out_r' }, to: { instance: 'm_out', port: 'in_r' }, normalled: false },
]);
const wasmPath = path.join(root, 'WebUI', 'src', 'wasm', 'abdm_dsp.wasm');
const loadWasm = async () => { const buf = fs.readFileSync(wasmPath); return buf.buffer.slice(buf.byteOffset, buf.byteOffset + buf.byteLength); };

export const rackWithSat = () => {
  const rack = createEmptyFxRack('fx1');
  rack.chassis.limiterEnabled = false;
  rack.chassis.slots[0] = {
    ...createEmptyFxRackSlot(0), engine: 5, algoId: 'tape_sat', name: 'Sat',
    p1: 0.5, p2: 0.5, p3: 0.7, p4: 0.2, p5: 0.15,
  };
  return rack;
};

export const rackWithEngine = (engine, algoId, extra = {}) => {
  const rack = createEmptyFxRack('fx1');
  rack.chassis.limiterEnabled = false;
  rack.chassis.slots[0] = { ...createEmptyFxRackSlot(0), engine, algoId, name: algoId, ...extra };
  return rack;
};

export const patchFor = (rack) => {
  const raw = {
    format: 'abdmod', schemaVersion: 1, metadata: { name: 'preset prueba' },
    engine: { rackSkin: 'moog', polyphonyVoices: 1 },
    rack: { rowWidthHp: 84, modules }, cables, fxRack: rack,
  };
  const parsed = parseAndValidateAbdmod(raw, catalog);
  assert.equal(parsed.ok, true, `errores: ${parsed.errors?.join('; ')}`);
  return parsed.patch;
};

export const renderRack = async (rack, durationSec = 0.4) => {
  const res = await renderPatchToWav({
    patch: patchFor(rack), catalog, durationSec, sampleRate: 48000, bitDepth: 16,
    midiEvents: [{ frame: 64, type: 'noteOn', note: 36, velocity: 0.9 }, { frame: 16000, type: 'noteOff', note: 36 }],
    loadWasm,
  });
  return { res, samples: decodeWavHeaderAndSamples(res.wavBuffer).channels[0] };
};

export const maxSampleDiff = (a, b) => {
  let maxDiff = 0;
  for (let i = 0; i < Math.min(a.samples.length, b.samples.length); i++) maxDiff = Math.max(maxDiff, Math.abs(a.samples[i] - b.samples[i]));
  return maxDiff;
};
