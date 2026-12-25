import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { parseAndValidateAbdmod, serializeAbdmod, stringifyAbdmod } from '../WebUI/src/io/patchSerializer.mjs';
import { FX_RACK_REPLACE_INTERNAL_FIELD, normalizeFxRack } from '../WebUI/src/io/fxRackPatch.mjs';
import {
  FX_RACK_EQUIVALENCE_KEYS, FX_RACK_EQUIVALENCE_TABLE, FX_RACK_EQUIVALENCE_VERSION,
  FX_RACK_INTERNAL_REPLACEMENT_VERSION, fxRackEquivalentSlot, fxRackWithInternalReplacement,
  isFxRackInternalReplacementEnabled,
} from '../WebUI/src/io/fxRackEquivalence.mjs';
import { catalog, modules, p12, rackRaw, root } from './lib/fxRackTestFixtures.mjs';

test('9.7.1: tabla cerrada con version propia y todas las filas convertibles a bahias validas', () => {
  assert.equal(FX_RACK_EQUIVALENCE_VERSION, 1);
  assert.equal(FX_RACK_INTERNAL_REPLACEMENT_VERSION, FX_RACK_EQUIVALENCE_VERSION);
  assert.equal(FX_RACK_EQUIVALENCE_TABLE.version, 1);
  assert.equal(FX_RACK_EQUIVALENCE_KEYS.length, 42);
  assert.equal(fxRackEquivalentSlot('no.existe'), null);
  for (const key of FX_RACK_EQUIVALENCE_KEYS) {
    assert.equal(FX_RACK_EQUIVALENCE_TABLE.rows[key], FX_RACK_EQUIVALENCE_TABLE.rows[key]);
    const slot = fxRackEquivalentSlot(key);
    assert.ok(slot, key);
    assert.equal(p12(slot).length, 12);
    for (const v of [...p12(slot), slot.mix]) assert.ok(Number.isFinite(v) && v >= 0 && v <= 1, `${key}: ${v}`);
    const rack = rackRaw();
    rack.chassis.slots[0] = slot;
    const norm = normalizeFxRack(rack, modules);
    assert.ok(norm, key);
    const row = FX_RACK_EQUIVALENCE_TABLE.rows[key];
    if (row.engine !== 0 || row.algoId !== 'bypass') {
      assert.equal(norm.chassis.slots[0].engine, row.engine, key);
      assert.equal(norm.chassis.slots[0].algoId, row.algoId, key);
    }
  }
});

test('Korg MS2000 y Access Virus: controles, bypass y modos', () => {
  const modOff = fxRackEquivalentSlot('ms2000.mod_chorus_flanger', { modFxOn: 0 });
  assert.deepEqual([modOff.algoId, modOff.bypass], ['ms2000_chorus_flanger', 1]);
  const modOn = fxRackEquivalentSlot('ms2000.mod_phaser', { modFxOn: 1, modFxSpeed: 127, modFxDepth: 64, modFxFeedback: 0 });
  assert.deepEqual([modOn.bypass, modOn.p1, modOn.p2, modOn.p3], [0, 1, 0.50394, 0.5]);
  const msDelay = fxRackEquivalentSlot('ms2000.delay', { delayTime: 127, delayType: 2 });
  assert.deepEqual([msDelay.p1, msDelay.p4, msDelay.mix], [1, 1, 0.35]);
  assert.equal(fxRackEquivalentSlot('ms2000.delay', { delayOn: 0 }).bypass, 1);
  assert.equal(fxRackEquivalentSlot('ms2000.distortion', { ampDistortion: 0 }).bypass, 1);
  assert.equal(fxRackEquivalentSlot('ms2000.distortion', { ampDistortion: 1 }).bypass, 0);
  const eq = fxRackEquivalentSlot('ms2000.eq', { eqLowGain: 64, eqLowFreq: 3, eqHighGain: 0, eqHighFreq: 0 });
  assert.deepEqual(p12(eq).slice(0, 4), [0.5, 1, 0, 0]);

  const satOff = fxRackEquivalentSlot('virus.saturation', { dist_type: 0 });
  assert.deepEqual([satOff.bypass, satOff.p1], [1, 0]);
  const satOn = fxRackEquivalentSlot('virus.saturation', { dist_type: 11, dist_intensity: 127 });
  assert.deepEqual([satOn.bypass, satOn.p1, satOn.p2, satOn.p3], [0, 1, 1, 0.65]);
  const vChr = fxRackEquivalentSlot('virus.chorus', { chorus_rate: 127, chorus_depth: 64, chorus_mix: 127 });
  assert.deepEqual([vChr.engine, vChr.algoId, vChr.p1, vChr.p2, vChr.mix], [3, 'stereo_chorus', 1, 0.50394, 1]);
  const vDelay = fxRackEquivalentSlot('virus.delay', { fx_mode: 'DLY', delay_time: 127, delay_feedback: 127, delay_color: 64, fx_send: 127, delayPingPong: 1 });
  assert.deepEqual([vDelay.mode, vDelay.bypass, vDelay.p1, vDelay.p2, vDelay.p3, vDelay.mix], [1, 0, 1, 0.92, 0.49606, 1]);
  assert.equal(fxRackEquivalentSlot('virus.delay', { fx_mode: 'REV2' }).bypass, 1);
  const vRev4 = fxRackEquivalentSlot('virus.reverb', { fx_mode: 'REV4', delay_color: 127, delay_depth: 127, fx_send: 127 });
  assert.deepEqual([vRev4.mode, vRev4.bypass, vRev4.p1, vRev4.p2, vRev4.p3, vRev4.p4, vRev4.p5, vRev4.mix], [4, 0, 0.65, 1, 0.92, 0.25, 0, 1]);
  assert.equal(fxRackEquivalentSlot('virus.reverb', { fx_mode: 'REV3', reverb_decay: 127 }).p1, 1);
  assert.equal(fxRackEquivalentSlot('virus.reverb', { fx_mode: 'OFF' }).bypass, 1);
});

test('Akai: S5000/S6000, EB16, S2000 y Z4/Z8 con preset y modos', () => {
  const s56Rev = fxRackEquivalentSlot('akai_s56.reverb', { reverbDecay: 80, reverbType: 10, reverbPreDelay: 25, reverbLevel: 60 });
  assert.deepEqual([s56Rev.engine, s56Rev.p1, s56Rev.p2, s56Rev.p3, s56Rev.p4, s56Rev.p5, s56Rev.preset, s56Rev.mix], [1, 0.8, 0.45, 0.85, 0.25, 0, 10, 0.6]);
  const s56Delay = fxRackEquivalentSlot('akai_s56.delay', { delayTime: 50, delayFeedback: 40, delayType: 2, send: 70 });
  assert.deepEqual([s56Delay.p1, s56Delay.p2, s56Delay.preset, s56Delay.mix], [0.5, 0.4, 2, 0.7]);
  const tape = fxRackEquivalentSlot('akai_s56.tape_echo', { delayTime: 50, delayFeedback: 40, send: 70 });
  assert.deepEqual([tape.engine, tape.algoId, tape.preset, tape.p3, tape.mix], [2, 'space_echo', 3, 0.8, 0.7]);
  const ebRev = fxRackEquivalentSlot('akai_eb16.reverb', { time: 0.6, preDelay: 50, type: 2 });
  assert.deepEqual([ebRev.engine, ebRev.algoId, ebRev.p1, ebRev.p4, ebRev.preset], [90, 'akai_eb16_reverb', 0.6, 0.2, 2]);
  const ebMod = fxRackEquivalentSlot('akai_eb16.mod', { speed: 0.7, depth: 0.8, spread: 0.9, type: 3 });
  assert.deepEqual([ebMod.engine, ebMod.algoId, ...p12(ebMod).slice(0, 4), ebMod.preset], [91, 'akai_eb16_mod', 0.7, 0.8, 0.5, 0.9, 3]);
  const ebDelay = fxRackEquivalentSlot('akai_eb16.delay', { time: 0.4, feedback: 0.35, mode: 2 });
  assert.deepEqual([ebDelay.engine, ebDelay.algoId, ebDelay.mode, ebDelay.preset], [92, 'akai_eb16_delay', 2, 2]);
  const s2k = fxRackEquivalentSlot('akai_s2000.delay', { time: 0.9, scale: 1.5, feedback: 0.4, mode: 1 });
  assert.deepEqual([s2k.engine, s2k.algoId, s2k.p1, s2k.p2, s2k.p3, s2k.mode], [93, 'akai_s2000_delay', 1, 0.66667, 0.4, 1]);
  const s2kLfo = fxRackEquivalentSlot('akai_s2000.delay', { lfoSpeed: 4, lfoDepth: 12 });
  assert.deepEqual([s2kLfo.p5, s2kLfo.p6], [0.49875, 0.5]);
  const zRev = fxRackEquivalentSlot('akai_z48.reverb', { time: 0.6, level: 50, type: 17 });
  assert.deepEqual([zRev.engine, zRev.algoId, zRev.p1, zRev.preset, zRev.mix, zRev.p5], [1, 'akai_z48_reverb', 0.6, 17, 0.5, 0]);
  const zDelayPing = fxRackEquivalentSlot('akai_z48.delay', { type: 3 });
  assert.deepEqual([zDelayPing.engine, zDelayPing.preset, zDelayPing.mode], [4, 3, 1]);
  assert.equal(fxRackEquivalentSlot('akai_z48.delay', { type: 2 }).mode, 0);
  const zDyn = fxRackEquivalentSlot('akai_z48.dynamics', { threshold: 0.3, type: 2 });
  assert.deepEqual([zDyn.engine, zDyn.algoId, zDyn.p1, zDyn.p4, zDyn.preset, zDyn.mix], [8, 'akai_z48_dynamics', 0.3, 0.75, 2, 1]);
  const zTone = fxRackEquivalentSlot('akai_z48.tone', { midGain: 0.7, highGain: 0.2 });
  assert.deepEqual([zTone.engine, zTone.algoId, zTone.p1, zTone.p4, zTone.preset], [7, 'akai_z48_tone', 0.7, 0.2, 0]);
});

test('Otros: CZ-101, Emax2, TB-303, Neuron, AbyssMind y NEURONik', () => {
  const czDrive = fxRackEquivalentSlot('cz101.drive', { DRIVE_AMOUNT: 0.25, DRIVE_COLOR: 0.7, DRIVE_MIX: 0.7 });
  assert.deepEqual([czDrive.algoId, czDrive.p1, czDrive.p2, czDrive.p4, czDrive.mix], ['tape_sat', 0.25, 0.7, 0.8, 0.7]);
  const czChr = fxRackEquivalentSlot('cz101.chorus', { CHORUS_RATE: 10, CHORUS_DEPTH: 0.6, CHORUS_MIX: 0.4 });
  assert.deepEqual([czChr.p1, czChr.p2, czChr.p4, czChr.mix], [1, 0.6, 0, 0.4]);
  const czDly = fxRackEquivalentSlot('cz101.delay', { DELAY_TIME: 1, DELAY_FEEDBACK: 0.475, DELAY_MIX: 0.3 });
  assert.deepEqual([czDly.p1, czDly.p2, czDly.mix], [0.5, 0.5, 0.3]);
  const czRev = fxRackEquivalentSlot('cz101.reverb', { REVERB_SIZE: 0.8, REVERB_MIX: 0.4 });
  assert.deepEqual([czRev.p3, czRev.mix, czRev.p5], [0.8, 0.4, 0]);
  const emax = fxRackEquivalentSlot('emax2.chorus', { chorus: 127 });
  assert.deepEqual([emax.p1, emax.p4, emax.mix], [1, 0, 1]);
  const tbOff = fxRackEquivalentSlot('tb303.overdrive', { driveType: 'OFF', drive: 64 });
  assert.deepEqual([tbOff.engine, tbOff.algoId, tbOff.bypass], [0, 'bypass', 1]);
  const tbRat = fxRackEquivalentSlot('tb303.overdrive', { driveType: 'RAT', drive: 127 });
  assert.deepEqual([tbRat.engine, tbRat.algoId, tbRat.bypass, tbRat.p1, tbRat.p4], [5, 'oversampled_dist', 0, 1, 0.8]);
  const nDelay = fxRackEquivalentSlot('neuron.master_delay', { SoundMFXDelayLTime: 500, SoundMFXDelayRTime: 500, SoundMFXDelayFeedback: 0, SoundMFXDelayFdbkDamp: 127, SoundMFXDelayMix: 127 });
  assert.deepEqual([nDelay.algoId, nDelay.p1, nDelay.p2, nDelay.p3, nDelay.mix], ['stereo_delay', 0.5, 0.50394, 1, 1]);
  const nRev = fxRackEquivalentSlot('neuron.master_reverb', { SoundMFXRevDecayTime: 127, SoundMFXRevHFDamp: 127, SoundMFXReverbRoom: 4, SoundMFXReverbMix: 127 });
  assert.deepEqual([nRev.algoId, nRev.p1, nRev.p2, nRev.p3, nRev.p4, nRev.p5, nRev.mix], ['zita', 1, 1, 1, 0.1, 0, 1]);
  assert.deepEqual([fxRackEquivalentSlot('neuron.master_reverb', { RevDecayTime: 127 }).p1], [1]);

  const am = fxRackEquivalentSlot('abyss_mind.fx_slot', { slot: 1, fxId: 10, fx1_param1: 128, fx1_param2: 255, fx1_gain: 0.6, fx_mode: 0 });
  assert.deepEqual([am.engine, am.algoId, am.p1, am.p2, am.p3, am.mix, am.bypass], [3, 'stereo_chorus', 0.50196, 1, 0.5, 0.6, 0]);
  assert.equal(fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 10, fx1_gain: 150 }).mix, 1);
  assert.equal(fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 10, fx1_gain: 75 }).mix, 0.5);
  assert.deepEqual([fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 13 }).algoId, fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 49 }).algoId], ['stereo_delay', 'vocoder']);
  assert.equal(fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 0 }).bypass, 1);
  assert.equal(fxRackEquivalentSlot('abyss_mind.fx_slot', { fxId: 10, fx_mode: 2 }).bypass, 1);
  assert.equal('parallelGain' in am, false);

  const nk = fxRackEquivalentSlot('neuronik.fx_slot', { slot: 1, fx1Type: 3, fx1Param1: 0.2, fx1Param12: 0.9, fx1Mix: 0.6 });
  assert.deepEqual([nk.engine, nk.algoId, nk.p1, nk.p12, nk.mix, nk.bypass], [1, 'zita', 0.2, 0.9, 0.6, 0]);
  assert.deepEqual([fxRackEquivalentSlot('neuronik.fx_slot', { fxType: 9 }).algoId, fxRackEquivalentSlot('neuronik.fx_slot', { fxType: 9 }).engine], ['akai_eb16_reverb', 90]);
  assert.deepEqual([fxRackEquivalentSlot('neuronik.fx_slot', { fxType: 'Juno BBD Chorus' }).algoId, fxRackEquivalentSlot('neuronik.fx_slot', { fxType: 'Juno BBD Chorus' }).engine], ['bbd_chorus', 3]);
  assert.equal(fxRackEquivalentSlot('neuronik.fx_slot', { fxType: 0 }).bypass, 1);
});

test('modo opcional: apagado o ausente no cambia el patch; activo guarda la bandera y las bahias', () => {
  const old = normalizeFxRack(rackRaw(), modules);
  assert.equal(old[FX_RACK_REPLACE_INTERNAL_FIELD], undefined);
  assert.equal(isFxRackInternalReplacementEnabled(old), false);
  const oldText = stringifyAbdmod(serializeAbdmod({ metadata: { name: 'Rack' }, modules, cables: [], fxRack: old }));
  assert.equal('replaceInternalFx' in JSON.parse(oldText).fxRack, false);
  const parsedOld = parseAndValidateAbdmod(oldText, catalog);
  assert.equal(parsedOld.ok, true, `Errores: ${parsedOld.errors?.join('; ')}`);
  assert.deepEqual(parsedOld.patch.fxRack, old);
  assert.equal(parsedOld.warnings.length, 0);

  const off = fxRackWithInternalReplacement(old, [{ effect: 'virus.reverb' }], { enabled: false });
  assert.deepEqual(off, old);
  assert.equal(fxRackWithInternalReplacement(null, [], { enabled: false }), null);

  const warnings = [];
  const active = fxRackWithInternalReplacement(old, [
    { effect: 'd50.boss_reverb', params: { reverbType: 31, reverbBalance: 100 } },
    { effect: 'juno.chorus', params: { chorusMode: 'I+II' } },
    { effect: 'no.existe' },
  ], { warnings });
  assert.equal(isFxRackInternalReplacementEnabled(active), true);
  assert.equal(active[FX_RACK_REPLACE_INTERNAL_FIELD], true);
  assert.equal(active.chassis.topology, 2);
  assert.equal(active.chassis.limiterEnabled, true);
  assert.deepEqual([active.chassis.slots[0].engine, active.chassis.slots[0].algoId, active.chassis.slots[0].p1, active.chassis.slots[0].mix], [10, 'roland_boss_reverb', 1, 1]);
  assert.deepEqual([active.chassis.slots[1].engine, active.chassis.slots[1].algoId, active.chassis.slots[1].p3], [30, 'kr106_chorus', 1]);
  assert.deepEqual([active.chassis.slots[2].engine, active.chassis.slots[2].algoId], [0, 'bypass']);
  assert.ok(warnings.some((w) => w.includes('no.existe')));

  const activeText = stringifyAbdmod(serializeAbdmod({ metadata: { name: 'Rack' }, modules, cables: [], fxRack: active }));
  const parsedActive = parseAndValidateAbdmod(activeText, catalog);
  assert.equal(parsedActive.ok, true, `Errores: ${parsedActive.errors?.join('; ')}`);
  assert.equal(parsedActive.patch.fxRack[FX_RACK_REPLACE_INTERNAL_FIELD], true);
  assert.deepEqual(parsedActive.patch.fxRack.chassis.slots.slice(0, 2), active.chassis.slots.slice(0, 2));
  assert.equal('schemaVersion' in JSON.parse(activeText) && JSON.parse(activeText).schemaVersion, 1);
  assert.equal('replaceInternalFx' in JSON.parse(activeText).fxRack, true);

  const disabled = fxRackWithInternalReplacement(active, [], { enabled: false });
  assert.equal(isFxRackInternalReplacementEnabled(disabled), false);
  assert.deepEqual(disabled.chassis.slots, active.chassis.slots);
  assert.equal(disabled[FX_RACK_REPLACE_INTERNAL_FIELD], undefined);

  const invalidWarnings = [];
  const invalid = normalizeFxRack(rackRaw({ replaceInternalFx: 'si' }), modules, invalidWarnings);
  assert.equal(invalid[FX_RACK_REPLACE_INTERNAL_FIELD], undefined);
  assert.ok(invalidWarnings.some((w) => w.includes('replaceInternalFx')));
  const explicitFalse = normalizeFxRack(rackRaw({ replaceInternalFx: false }), modules);
  assert.equal(explicitFalse[FX_RACK_REPLACE_INTERNAL_FIELD], undefined);

  const schema = JSON.parse(fs.readFileSync(path.join(root, 'specs', 'schema', 'patch.schema.json'), 'utf8'));
  assert.equal(schema.properties.fxRack.properties.replaceInternalFx.type, 'boolean');
  assert.equal(schema.properties.fxRack.required.includes('replaceInternalFx'), false);
  assert.deepEqual(Object.keys(FX_RACK_EQUIVALENCE_TABLE.rows).sort(), [...FX_RACK_EQUIVALENCE_KEYS].sort());
});
