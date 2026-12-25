import test from 'node:test';
import assert from 'node:assert/strict';
import { fxRackEquivalentSlot } from '../WebUI/src/io/fxRackEquivalence.mjs';
import { p12 } from './lib/fxRackTestFixtures.mjs';

test('Roland LA: D-50 Boss, MT-32/CM-32L, multi-chorus y Tone EQ', () => {
  const boss = fxRackEquivalentSlot('d50.boss_reverb', { reverbType: 10, reverbBalance: 60 });
  assert.deepEqual([boss.engine, boss.algoId, boss.p1, boss.p2, boss.mix, boss.mode], [10, 'roland_boss_reverb', 0.32258, 1, 0.6, 0]);
  const mtBase = fxRackEquivalentSlot('mt32.reverb', { reverbType: 2, reverbBalance: 80 });
  assert.deepEqual([...p12(mtBase).slice(0, 4), mtBase.mix], [0.66667, 0.55, 0.5, 0.85, 0.8]);
  assert.equal(fxRackEquivalentSlot('mt32.reverb', { modelProfile: 3 }).p3, 0);
  assert.equal(fxRackEquivalentSlot('mt32.reverb', { modelProfile: 4 }).p3, 0);
  const chorus = fxRackEquivalentSlot('la.multi_chorus', { chorusRate: 50, chorusDepth: 25, chorusType: 7, chorusBalance: 40 });
  assert.deepEqual([chorus.p1, chorus.p2, chorus.p3, chorus.mix], [0.5, 0.25, 1, 0.4]);
  const eq = fxRackEquivalentSlot('la.tone_eq', { lowEqGain: 12, lowEqFreq: 4, highEqGain: 18, highEqFreq: 12, highEqQ: 2 });
  assert.deepEqual(p12(eq).slice(0, 5), [0.5, 0.26667, 0.75, 0.57143, 0.25]);
  assert.equal(eq.mix, 1);
});

test('Roland JV/GS/MC-303 y Juno', () => {
  const jvRev = fxRackEquivalentSlot('jv.reverb', { reverb: { program: 7, mix: 0.6 }, chorus: {} });
  assert.deepEqual([jvRev.p1, jvRev.mix], [1, 0.6]);
  const mcRev = fxRackEquivalentSlot('jv.reverb', { 'fx.reverbMacro': 7, 'fx.reverbTime': 127, 'fx.reverbSend': 127 });
  assert.deepEqual([mcRev.p1, mcRev.p2, mcRev.mix], [1, 1, 1]);
  const mcChr = fxRackEquivalentSlot('jv.chorus', { 'fx.chorusMacro': 7, 'fx.chorusRate': 0.6, 'fx.chorusDepth': 0.3, 'fx.chorusFeedback': 0.25, 'fx.chorusSend': 127 });
  assert.deepEqual([mcChr.p1, mcChr.p2, mcChr.p3, mcChr.p4, mcChr.mix], [0.6, 0.3, 1, 0.25, 1]);
  const gs = fxRackEquivalentSlot('gs.delay', { delayMacro: 9, delayTime: 127, delayFeedback: 64, delaySend: 127, delayLevel: 1 });
  assert.deepEqual([gs.p1, gs.p2, gs.p3, gs.p4, gs.p5, gs.mix], [1, 1, 0.75197, 0, 1, 1]);
  const junoII = fxRackEquivalentSlot('juno.chorus', { chorusMode: 'II', chorusRate: 64, effectDepth: 50 });
  assert.deepEqual([junoII.p1, junoII.p2, junoII.p3, junoII.p4, junoII.mix], [0.50394, 0.45, 0.5, 0.7, 0.3937]);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorusMode: 'I+II' }).p3, 1);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorusMode: 'I' }).p3, 0);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorus_mode: 0 }).bypass, 1);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorus_mode: 1 }).p3, 0);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorus_mode: 2 }).p3, 0.5);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorus_mode: 3 }).p3, 1);
  assert.equal(fxRackEquivalentSlot('juno.chorus', { chorus2: 1 }).p3, 0.5);
});
