// Conversores B de la tabla 9.7.1: Akai, CZ-101, Emax2, TB-303 y Neuron.

import { r5, anyValue, rawValue, norm, direct, indexOf, isOn } from './fxRackEquivalenceConvertCore.mjs';

export const CONVERTERS_B = Object.freeze({
  'akai_s56.reverb': (p) => {
    const type = rawValue(p, ['reverbType', 'type']);
    return {
      p: [norm(p, ['reverbDecay'], 100, 0.5), 0.45, type === undefined ? 0.45 : r5(0.35 + 0.5 * Math.max(0, Math.min(10, Math.round(type))) / 10),
        norm(p, ['reverbPreDelay'], 100, 0)],
      preset: type === undefined ? 0 : Math.max(0, Math.min(10, Math.round(type))),
      mix: norm(p, ['reverbLevel', 'level'], 100, 0),
    };
  },
  'akai_s56.delay': (p) => ({
    p: [norm(p, ['delayTime'], 100, 0.35), norm(p, ['delayFeedback'], 100, 0.3)],
    preset: indexOf(p, ['delayType', 'type'], 0, 0, 3),
    mix: norm(p, ['send', 'sendLevel', 'busSend'], 100, 0.35),
  }),
  'akai_s56.tape_echo': (p) => ({
    p: [norm(p, ['delayTime'], 100, 0.35), norm(p, ['delayFeedback'], 100, 0.3)],
    preset: 3,
    mix: norm(p, ['send', 'sendLevel', 'busSend'], 100, 0.35),
  }),
  'akai_s56.mod': (p) => ({
    p: [norm(p, ['chorusRate'], 100, 0.3), norm(p, ['chorusDepth'], 100, 0.25)],
    preset: indexOf(p, ['chorusType', 'type'], 0, 0, 5),
    mix: norm(p, ['send', 'sendLevel', 'busSend'], 100, 0.35),
  }),
  'akai_eb16.reverb': (p) => ({
    p: [direct(p, ['time', 'reverbTime'], 0.5), direct(p, ['damping', 'damp'], 0.45), direct(p, ['diffusion'], 0.5),
      norm(p, ['preDelay', 'preDelayMs'], 250, 0.1)],
    preset: indexOf(p, ['preset', 'type', 'reverbType'], 0, 0, 3),
    mix: direct(p, ['mix'], 0.35),
  }),
  'akai_eb16.mod': (p) => ({
    p: [direct(p, ['speed', 'rate'], 0.5), direct(p, ['depth'], 0.5), 0.5, direct(p, ['spread'], 0.5)],
    preset: indexOf(p, ['preset', 'type', 'modType'], 0, 0, 3),
    mix: direct(p, ['mix'], 0.35),
  }),
  'akai_eb16.delay': (p) => {
    const type = rawValue(p, ['mode', 'delayMode', 'type', 'delayType', 'preset']);
    return {
      p: [direct(p, ['time', 'delayTime'], 0.4), direct(p, ['feedback', 'fb'], 0.35), direct(p, ['damping'], 0.5)],
      mode: type === undefined ? 0 : Math.max(0, Math.min(2, Math.round(type))),
      preset: type === undefined ? 0 : Math.max(0, Math.min(2, Math.round(type))),
      mix: direct(p, ['mix'], 0.35),
    };
  },
  'akai_s2000.delay': (p) => {
    const scale = rawValue(p, ['scale', 'delayScale', 'escala']);
    const time = rawValue(p, ['time', 'delayTime', 'tiempo']);
    const speed = rawValue(p, ['lfoSpeed', 'lfoRate', 'lfoSpeedHz']);
    const depth = rawValue(p, ['lfoDepth', 'lfoDepthSamples']);
    return {
      p: [time === undefined ? 0.19101 : r5((time - 0.01) / 0.89),
        scale === undefined ? 0.33333 : r5((Math.max(0.5, Math.min(2, scale)) - 0.5) / 1.5),
        direct(p, ['feedback'], 0.45), direct(p, ['damping'], 0.35),
        speed === undefined ? 0.1604 : r5((speed - 0.02) / 7.98),
        depth === undefined ? 0.16667 : r5(depth / 24)],
      mode: indexOf(p, ['mode', 'delayMode', 'type'], 0, 0, 2),
      mix: 0.35,
    };
  },
  'akai_z48.reverb': (p) => {
    const level = rawValue(p, ['level', 'nivel']);
    return {
      p: [direct(p, ['time', 'reverbTime', 'decay'], 0.5), direct(p, ['damping', 'damp'], 0.45),
        direct(p, ['size', 'roomSize'], 0.5), direct(p, ['preDelay', 'preDelayMs'], 0.15)],
      preset: indexOf(p, ['type', 'reverbType', 'preset'], 0, 0, 17),
      mix: level !== undefined ? r5(level / 100) : direct(p, ['mix'], 0.3),
    };
  },
  'akai_z48.delay': (p) => {
    const type = indexOf(p, ['type', 'preset', 'delayType'], 0, 0, 6);
    return {
      p: [direct(p, ['time', 'delayTime'], 0.5), direct(p, ['feedback'], 0.35), direct(p, ['highCut', 'hfCut', 'damping'], 0.5),
        direct(p, ['offset'], 0.5)],
      preset: type,
      mode: type === 3 || isOn(p, ['pingPong', 'ping_pong', 'mode']) ? 1 : 0,
      mix: 0.35,
    };
  },
  'akai_z48.modulation': (p) => ({
    p: [direct(p, ['speed', 'rate'], 0.35), direct(p, ['depth'], 0.45), direct(p, ['spread'], 0.5)],
    preset: indexOf(p, ['type', 'preset', 'modType'], 0, 0, 16),
    mix: 0.35,
  }),
  'akai_z48.dynamics': (p) => ({
    p: [direct(p, ['threshold', 'thresh'], 0.5), direct(p, ['time'], 0.5), direct(p, ['bias', 'polarization', 'polarizacion'], 0.5),
      direct(p, ['outputGain', 'output_gain', 'gain', 'level'], 0.75)],
    preset: indexOf(p, ['type', 'preset', 'dynType'], 0, 0, 2),
    mix: 1,
  }),
  'akai_z48.tone': (p) => ({
    p: [direct(p, ['lowMidGain', 'midGain'], 0.5), direct(p, ['lowMidFreq', 'midFreq'], 0.5),
      direct(p, ['lowShelfGain', 'lowGain'], 0.5), direct(p, ['highShelfGain', 'highGain'], 0.5)],
    preset: 0, mix: 1,
  }),
  'cz101.drive': (p) => ({
    p: [direct(p, ['DRIVE_AMOUNT', 'driveAmount'], 0), direct(p, ['DRIVE_COLOR', 'driveColor'], 0.5), 0.5, 0.8],
    mix: direct(p, ['DRIVE_MIX', 'driveMix'], 0),
  }),
  'cz101.chorus': (p) => {
    const rate = rawValue(p, ['CHORUS_RATE', 'chorusRate']);
    return {
      p: [rate === undefined ? 0.0404 : r5((Math.max(0.1, Math.min(10, rate)) - 0.1) / 9.9), direct(p, ['CHORUS_DEPTH', 'chorusDepth'], 0.2)],
      mix: direct(p, ['CHORUS_MIX', 'chorusMix'], 0.3),
    };
  },
  'cz101.delay': (p) => ({
    p: [norm(p, ['DELAY_TIME', 'delayTime'], 2, 0.25), norm(p, ['DELAY_FEEDBACK', 'delayFeedback'], 0.95, 0.31579)],
    mix: direct(p, ['DELAY_MIX', 'delayMix'], 0),
  }),
  'cz101.reverb': (p) => ({
    p: [0.5, 0.5, direct(p, ['REVERB_SIZE', 'reverbSize'], 0.5), 0.1],
    mix: direct(p, ['REVERB_MIX', 'reverbMix'], 0.2),
  }),
  'emax2.chorus': (p) => ({
    p: [norm(p, ['chorus'], 127, 0)],
    mix: norm(p, ['chorus'], 127, 0),
  }),
  'tb303.overdrive': (p) => {
    const rawType = anyValue(p, ['driveType', 'drive_type']);
    const text = rawType === undefined ? 'SOFT' : String(rawType).trim().toUpperCase();
    const off = text === 'OFF' || text === '0';
    const rat = text === 'RAT' || text === '2';
    return {
      algoId: off ? 'bypass' : (rat ? 'oversampled_dist' : 'tape_sat'),
      engine: off ? 0 : 5,
      p: [norm(p, ['drive', 'DRIVE_AMOUNT'], 127, 0.14173)],
      bypass: off || p.bypass === true,
    };
  },
  'neuron.master_delay': (p) => {
    const l = rawValue(p, ['SoundMFXDelayLTime', 'LTime']);
    const r = rawValue(p, ['SoundMFXDelayRTime', 'RTime']);
    const fb = rawValue(p, ['SoundMFXDelayFeedback', 'Feedback']);
    return {
      p: [l !== undefined || r !== undefined ? r5(((l ?? 0) + (r ?? 0)) / 2000) : 0.35,
        fb === undefined ? 0.4 : r5((fb + 64) / 127),
        norm(p, ['SoundMFXDelayFdbkDamp', 'FdbkDamp'], 127, 0.45)],
      mix: norm(p, ['SoundMFXDelayMix', 'Mix'], 127, 0.35),
    };
  },
  'neuron.master_reverb': (p) => ({
    p: [norm(p, ['SoundMFXRevDecayTime', 'RevDecayTime'], 127, 0.55),
      norm(p, ['SoundMFXRevHFDamp', 'RevHFDamp'], 127, 0.45),
      norm(p, ['SoundMFXReverbRoom', 'SoundMFXRevRoom', 'Room'], 4, 0.6)],
    mix: norm(p, ['SoundMFXReverbMix', 'Mix'], 127, 0.3),
  }),
});
