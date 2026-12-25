// Conversores A de la tabla 9.7.1: Roland LA/JV/GS, Juno, MS2000 y Virus.

import { r5, anyValue, rawValue, norm, direct, centered, isOff, mt32Chip, junoMode, virusMode, virusPingPong } from './fxRackEquivalenceConvertCore.mjs';

export const CONVERTERS_A = Object.freeze({
  'd50.boss_reverb': (p) => ({
    p: [norm(p, ['reverbType', 'reverb_type'], 31, 0.06452)],
    mix: norm(p, ['reverbBalance', 'reverb_balance'], 100, 0.35),
  }),
  'mt32.reverb': (p) => ({
    p: [norm(p, ['reverbType', 'reverb_type'], 3, 0), 0.55, mt32Chip(p), 0.85],
    mix: norm(p, ['reverbBalance', 'reverb_balance'], 100, 0.35),
  }),
  'la.multi_chorus': (p) => ({
    p: [norm(p, ['chorusRate', 'chorus_rate', 'u.chorusRate', 'l.chorusRate', 'u_chorusRate', 'l_chorusRate'], 100, 0.3),
      norm(p, ['chorusDepth', 'chorus_depth', 'u.chorusDepth', 'l.chorusDepth', 'u_chorusDepth', 'l_chorusDepth'], 100, 0.4),
      norm(p, ['chorusType', 'chorus_type', 'u.chorusType', 'l.chorusType', 'u_chorusType', 'l_chorusType'], 7, 0)],
    mix: norm(p, ['chorusBalance', 'chorus_balance', 'u.chorusBalance', 'l.chorusBalance', 'u_chorusBalance', 'l_chorusBalance'], 100, 0),
  }),
  'la.tone_eq': (p) => ({
    p: [norm(p, ['lowEqGain', 'u.lowEqGain', 'l.lowEqGain', 'u_lowEqGain', 'l_lowEqGain'], 24, 0.5),
      norm(p, ['lowEqFreq', 'u.lowEqFreq', 'l.lowEqFreq', 'u_lowEqFreq', 'l_lowEqFreq'], 15, 0.26667),
      norm(p, ['highEqGain', 'u.highEqGain', 'l.highEqGain', 'u_highEqGain', 'l_highEqGain'], 24, 0.5),
      norm(p, ['highEqFreq', 'u.highEqFreq', 'l.highEqFreq', 'u_highEqFreq', 'l_highEqFreq'], 21, 0.57143),
      norm(p, ['highEqQ', 'u.highEqQ', 'l.highEqQ', 'u_highEqQ', 'l_highEqQ'], 8, 0.25)],
    mix: 1,
  }),
  'jv.reverb': (p) => {
    const send = rawValue(p, ['fx.reverbSend', 'fx.reverb_send']);
    const mcTime = rawValue(p, ['fx.reverbTime', 'fx.reverb_time']);
    return {
      p: [norm(p, ['reverb.program', 'reverbProgram', 'fx.reverbMacro'], 7, 0.57143),
        mcTime !== undefined ? r5(mcTime / 127) : direct(p, ['reverb.time', 'reverbTime', 'reverb_time'], 0.58),
        direct(p, ['reverb.feedback', 'reverbFeedback', 'delayFeedback'], 0.4),
        direct(p, ['reverb.level', 'reverbLevel'], 0.8),
        direct(p, ['reverb.damping', 'reverbDamping'], 0.45)],
      mix: send !== undefined ? r5(send / 127) : direct(p, ['reverb.mix', 'reverbMix'], 0.3),
    };
  },
  'jv.chorus': (p) => {
    const macro = rawValue(p, ['fx.chorusMacro', 'fx.chorus_macro']);
    const send = rawValue(p, ['fx.chorusSend', 'fx.chorus_send']);
    return {
      p: [direct(p, ['chorus.rate', 'chorusRate', 'fx.chorusRate', 'fx.chorus_rate'], 0.35),
        direct(p, ['chorus.depth', 'chorusDepth', 'fx.chorusDepth', 'fx.chorus_depth'], 0.4),
        macro !== undefined ? r5(macro / 7) : norm(p, ['chorus.mode', 'chorusMode'], 7, 0),
        direct(p, ['chorus.feedback', 'chorusFeedback', 'feedback', 'fx.chorusFeedback', 'fx.chorus_feedback'], 0.15),
        direct(p, ['chorus.level', 'chorusLevel'], 0.8)],
      mix: send !== undefined ? r5(send / 127) : direct(p, ['chorus.mix', 'chorusMix'], 0.28),
    };
  },
  'gs.delay': (p) => ({
    p: [norm(p, ['delayMacro', 'fx.delayMacro'], 9, 0), norm(p, ['delayTime', 'fx.delayTime', 'fx.delay_time'], 127, 0.4),
      centered(p, ['delayFeedback', 'fx.delayFeedback', 'fx.delay_feedback'], 127, 0.5),
      0, direct(p, ['delayLevel', 'fx.delayLevel'], 0.8)],
    mix: norm(p, ['delaySend', 'fx.delaySend', 'delay_send', 'fx.delay_send'], 127, 0.35),
  }),
  'juno.chorus': (p) => {
    const mode = junoMode(p);
    return {
      p: [norm(p, ['chorusRate', 'chorus_rate'], 127, 0.50394), 0.45, mode === null ? 0 : mode, 0.7],
      mix: norm(p, ['effectDepth', 'effect_depth', 'chorusDepth'], 127, 0.3937),
      bypass: mode === null || p.bypass === true,
    };
  },
  'ms2000.mod_chorus_flanger': (p) => ({
    p: [norm(p, ['modFxSpeed'], 127, 0.31496), norm(p, ['modFxDepth'], 127, 0.50394), centered(p, ['modFxFeedback'], 127, 0.5)],
    bypass: isOff(p, ['modFxOn']) || p.bypass === true,
  }),
  'ms2000.mod_ensemble': (p) => ({
    p: [norm(p, ['modFxSpeed'], 127, 0.31496), norm(p, ['modFxDepth'], 127, 0.50394)],
    bypass: isOff(p, ['modFxOn']) || p.bypass === true,
  }),
  'ms2000.mod_phaser': (p) => ({
    p: [norm(p, ['modFxSpeed'], 127, 0.31496), norm(p, ['modFxDepth'], 127, 0.50394), centered(p, ['modFxFeedback'], 127, 0.5)],
    bypass: isOff(p, ['modFxOn']) || p.bypass === true,
  }),
  'ms2000.delay': (p) => ({
    p: [norm(p, ['delayTime'], 127, 0.31496), norm(p, ['delayDepth'], 127, 0.3937),
      norm(p, ['delayFeedback'], 127, 0.31496), norm(p, ['delayType'], 2, 0)],
    mix: 0.35,
    bypass: isOff(p, ['delayOn']) || p.bypass === true,
  }),
  'ms2000.distortion': (p) => ({ bypass: isOff(p, ['ampDistortion', 'amp_distortion']) || p.bypass === true }),
  'ms2000.eq': (p) => ({
    p: [norm(p, ['eqLowGain'], 128, 0.5), norm(p, ['eqLowFreq'], 3, 0.33333),
      norm(p, ['eqHighGain'], 128, 0.5), norm(p, ['eqHighFreq'], 3, 0.66667)],
  }),
  'virus.saturation': (p) => {
    const type = rawValue(p, ['dist_type', 'distType', 'sat_type', 'satType']);
    return {
      p: [type === undefined ? 0.09091 : r5(type / 11), norm(p, ['dist_intensity', 'distIntensity', 'intensity', 'drive', 'dist_amount', 'sat_intensity'], 127, 0)],
      bypass: (type !== undefined && Math.round(type) === 0) || p.bypass === true,
    };
  },
  'virus.chorus': (p) => ({
    p: [norm(p, ['chorus_rate', 'chorusRate'], 127, 0.54331), norm(p, ['chorus_depth', 'chorusDepth'], 127, 0.12598)],
    mix: norm(p, ['chorus_mix', 'chorusMix'], 127, 0),
  }),
  'virus.phaser': (p) => ({
    p: [norm(p, ['phaser_rate', 'phaserRate'], 127, 0.28346), norm(p, ['phaser_depth', 'phaserDepth'], 127, 0.88189),
      norm(p, ['phaser_feedback', 'phaserFeedback'], 127, 0.50394)],
    mix: norm(p, ['phaser_mix', 'phaserMix'], 127, 0),
  }),
  'virus.delay': (p) => {
    const fm = virusMode(anyValue(p, ['fx_mode', 'fxMode']));
    const fb = rawValue(p, ['delay_feedback', 'delayFeedback']);
    const color = rawValue(p, ['delay_color', 'delayColor']);
    return {
      p: [norm(p, ['delay_time', 'delayTime'], 127, 0.50394), fb === undefined ? 0 : r5(0.92 * fb / 127),
        color === undefined ? 0.49606 : r5(1 - color / 127)],
      mode: virusPingPong(p),
      mix: norm(p, ['fx_send', 'fxSend'], 127, 0),
      bypass: (fm !== undefined && fm !== 1) || p.bypass === true,
    };
  },
  'virus.reverb': (p) => {
    const fm = virusMode(anyValue(p, ['fx_mode', 'fxMode']));
    const mode = fm === undefined ? 2 : fm;
    const decay = rawValue(p, ['reverb_decay', 'reverbDecay']);
    const depth = rawValue(p, ['delay_depth', 'delayDepth']);
    const p1 = decay !== undefined ? r5(decay / 127) : (mode >= 2 && mode <= 4 ? [0.35, 0.5, 0.65][mode - 2] : 0.12598);
    const p3 = depth === undefined ? 0.92 : [0.25, 0.45, 0.72, 0.92][Math.max(0, Math.min(3, Math.trunc(depth)))];
    return {
      p: [p1, norm(p, ['delay_color', 'delayColor'], 127, 0.50394), p3],
      mode,
      mix: norm(p, ['fx_send', 'fxSend'], 127, 0),
      bypass: (fm !== undefined && (fm < 2 || fm > 4)) || p.bypass === true,
    };
  },
});
