// Tabla cerrada 9.7.1: efecto interno de emulacion -> bahia del chasis FX.
// Version propia de la tabla, independiente de schemaVersion y de fxRack.version.

export const FX_RACK_EQUIVALENCE_VERSION = 1;

const p12 = (...vals) => Object.freeze([...vals, ...Array(Math.max(0, 12 - vals.length)).fill(0.5)]);
const row = (emulation, effect, algoId, engine, mode, mix, p, preset = 0) => Object.freeze({
  emulation, effect, algoId, engine, mode, mix, p, preset,
});

const ROWS = Object.freeze({
  'd50.boss_reverb': row('Roland LA', 'D-50/D-550 Boss Reverb', 'roland_boss_reverb', 10, 0, 0.35, p12(0.06452, 1)),
  'mt32.reverb': row('Roland LA', 'MT-32/CM-32L/D-110 Reverb', 'roland_mt32_reverb', 11, 0, 0.35, p12(0, 0.55, 0.5, 0.85)),
  'la.multi_chorus': row('Roland LA', 'D-50/D-110 Multi-Chorus', 'roland_multi_chorus', 12, 0, 0, p12(0.3, 0.4, 0)),
  'la.tone_eq': row('Roland LA', 'D-50/D-110 Tone EQ', 'roland_tone_eq', 13, 0, 1, p12(0.5, 0.26667, 0.5, 0.57143, 0.25)),
  'jv.reverb': row('Roland JV/GS', 'Reverb PCM', 'roland_jv_reverb', 14, 0, 0.3, p12(0.57143, 0.58, 0.4, 0.8, 0.45)),
  'jv.chorus': row('Roland JV/GS', 'Stereo Chorus', 'roland_jv_chorus', 15, 0, 0.28, p12(0.35, 0.4, 0, 0.15, 0.8)),
  'gs.delay': row('Roland GS/MC-303', '3-Tap Delay', 'roland_gs_delay', 16, 0, 0.35, p12(0, 0.4, 0.5, 0)),
  'juno.chorus': row('Juno-60/106', 'BBD Chorus', 'kr106_chorus', 30, 0, 0.3937, p12(0.50394, 0.45, 0, 0.7)),
  'ms2000.mod_chorus_flanger': row('Korg MS2000', 'Mod FX Chorus/Flanger', 'ms2000_chorus_flanger', 17, 0, 1, p12(0.31496, 0.50394, 0.5)),
  'ms2000.mod_ensemble': row('Korg MS2000', 'Mod FX Ensemble', 'ms2000_ensemble', 18, 0, 1, p12(0.31496, 0.50394)),
  'ms2000.mod_phaser': row('Korg MS2000', 'Mod FX Phaser', 'ms2000_phaser', 19, 0, 1, p12(0.31496, 0.50394, 0.5)),
  'ms2000.delay': row('Korg MS2000', 'Delay', 'ms2000_delay', 20, 0, 0.35, p12(0.31496, 0.3937, 0.31496, 0)),
  'ms2000.distortion': row('Korg MS2000', 'Voice Distortion', 'ms2000_distortion', 21, 0, 1, p12(0.65, 0.6)),
  'ms2000.eq': row('Korg MS2000', '2-Band EQ', 'ms2000_eq', 22, 0, 1, p12(0.5, 0.33333, 0.5, 0.66667)),
  'virus.saturation': row('Access Virus B/C', 'Distortion/Saturation', 'virus_saturation', 94, 0, 1, p12(0.09091, 0, 0.65)),
  'virus.chorus': row('Access Virus B/C', 'Chorus', 'stereo_chorus', 3, 0, 0, p12(0.54331, 0.12598, 0.5, 0)),
  'virus.phaser': row('Access Virus B/C', 'Phaser', 'ms2000_phaser', 19, 0, 0, p12(0.28346, 0.88189, 0.50394)),
  'virus.delay': row('Access Virus B/C', 'Delay', 'stereo_delay', 4, 0, 0, p12(0.50394, 0, 0.49606)),
  'virus.reverb': row('Access Virus B/C', 'Reverb', 'zita', 1, 2, 0, p12(0.12598, 0.50394, 0.92, 0.25, 0)),
  'akai_s56.reverb': row('Akai S5000/S6000', 'Reverb', 'akai_s56_reverb', 1, 0, 0, p12(0.5, 0.45, 0.45, 0, 0)),
  'akai_s56.delay': row('Akai S5000/S6000', 'Delay', 'akai_s56_delay', 4, 0, 0.35, p12(0.35, 0.3, 0.5, 0.5)),
  'akai_s56.tape_echo': row('Akai S5000/S6000', 'Delay TapeEcho', 'space_echo', 2, 0, 0.35, p12(0.35, 0.3, 0.8, 0.5, 0.5)),
  'akai_s56.mod': row('Akai S5000/S6000', 'Modulation', 'akai_s56_mod', 3, 0, 0.35, p12(0.3, 0.25, 0.5, 0)),
  'akai_eb16.reverb': row('Akai EB16', 'Reverb', 'akai_eb16_reverb', 90, 0, 0.35, p12(0.5, 0.45, 0.5, 0.1)),
  'akai_eb16.mod': row('Akai EB16', 'Modulation', 'akai_eb16_mod', 91, 0, 0.35, p12(0.5, 0.5, 0.5, 0.5)),
  'akai_eb16.delay': row('Akai EB16', 'Delay', 'akai_eb16_delay', 92, 0, 0.35, p12(0.4, 0.35, 0.5)),
  'akai_s2000.delay': row('Akai S2000', 'Delay L7A1045', 'akai_s2000_delay', 93, 0, 0.35, p12(0.19101, 0.33333, 0.45, 0.35, 0.1604, 0.16667)),
  'akai_z48.reverb': row('Akai Z4/Z8', 'Reverb', 'akai_z48_reverb', 1, 0, 0.3, p12(0.5, 0.45, 0.5, 0.15, 0)),
  'akai_z48.delay': row('Akai Z4/Z8', 'Delay', 'akai_z48_delay', 4, 0, 0.35, p12(0.5, 0.35, 0.5, 0.5)),
  'akai_z48.modulation': row('Akai Z4/Z8', 'Modulation', 'akai_z48_modulation', 3, 0, 0.35, p12(0.35, 0.45, 0.5, 0)),
  'akai_z48.dynamics': row('Akai Z4/Z8', 'Dynamics', 'akai_z48_dynamics', 8, 0, 1, p12(0.5, 0.5, 0.5, 0.75)),
  'akai_z48.tone': row('Akai Z4/Z8', 'Tone EQ', 'akai_z48_tone', 7, 0, 1, p12(0.5, 0.5, 0.5, 0.5)),
  'cz101.drive': row('Casio CZ-101', 'Drive', 'tape_sat', 5, 0, 0, p12(0, 0.5, 0.5, 0.8)),
  'cz101.chorus': row('Casio CZ-101', 'Chorus', 'stereo_chorus', 3, 0, 0.3, p12(0.0404, 0.2, 0.5, 0)),
  'cz101.delay': row('Casio CZ-101', 'Delay', 'stereo_delay', 4, 0, 0, p12(0.25, 0.31579, 0.5, 0.5)),
  'cz101.reverb': row('Casio CZ-101', 'Reverb', 'zita', 1, 0, 0.2, p12(0.5, 0.5, 0.5, 0.1, 0)),
  'emax2.chorus': row('E-mu Emax2', 'Stereo Voice Chorus', 'stereo_chorus', 3, 0, 0, p12(0, 0.5, 0.5, 0)),
  'tb303.overdrive': row('Roland TB-303', 'Overdrive', 'tape_sat', 5, 0, 1, p12(0.14173, 0.5, 0.5, 0.8)),
  'neuron.master_delay': row('Hartmann Neuron', 'Master Delay', 'stereo_delay', 4, 0, 0.35, p12(0.35, 0.4, 0.45, 0.5)),
  'neuron.master_reverb': row('Hartmann Neuron', 'Master Reverb', 'zita', 1, 0, 0.3, p12(0.55, 0.45, 0.6, 0.1, 0)),
  'abyss_mind.fx_slot': row('Behringer DeepMind/AbyssMind', '4 Internal Bays', 'bypass', 0, 0, 0.5, p12()),
  'neuronik.fx_slot': row('NEURONik', 'FX1..FX4 Bus', 'bypass', 0, 0, 1, p12()),
});

export const FX_RACK_EQUIVALENCE_KEYS = Object.freeze(Object.keys(ROWS));
export const FX_RACK_EQUIVALENCE_TABLE = Object.freeze({ version: FX_RACK_EQUIVALENCE_VERSION, rows: ROWS });
export const getFxRackEquivalenceRow = (effectKey) => {
  const key = String(effectKey ?? '').trim();
  return Object.hasOwn(ROWS, key) ? ROWS[key] : null;
};
