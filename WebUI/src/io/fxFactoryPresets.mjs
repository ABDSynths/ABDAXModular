// Parametros de los presets de fabrica por motor, espejo de PolymorphicFxChassis::applyPresetToSlot.
// Solo usa las claves existentes del slot (p1..p12, mode, preset); el formato del patch no cambia.

const clampIdx = (v) => { const n = Number(v); return Number.isFinite(n) ? Math.max(0, Math.min(3, Math.trunc(n))) : 0; };
const rawIdx = (v) => { const n = Number(v); return Number.isFinite(n) ? Math.max(0, Math.trunc(n)) : 0; };

export function fxFactoryPresetParams(engine, presetIdx) {
  const e = Math.trunc(Number(engine) || 0);
  const i = clampIdx(presetIdx);
  switch (e) {
    case 10: return { p1: [0.065, 0.226, 0.516, 0.806][i], p2: 0.85 };
    case 11: return { p1: [0, 0.35, 0.65, 0.95][i], p2: 0.55, p3: i % 2 === 0 ? 1 : 0, p4: 0.85 };
    case 12: return { p1: 0.42, p2: 0.68, p3: [0, 0.286, 0.857, 1][i] };
    case 13: return { p1: [0.5, 0.68, 0.62, 0.38][i], p2: 0.27, p3: [0.5, 0.65, 0.42, 0.72][i], p4: 0.57, p5: 0.25 };
    case 14: return { p1: [0 / 7, 4 / 7, 5 / 7, 7 / 7][i], p2: 0.58, p3: 0.45, p4: 0.75, p5: 0.35 };
    case 15: return { p1: 0.4, p2: 0.55, p3: [0 / 7, 2 / 7, 4 / 7, 5 / 7][i], p4: 0.15, p5: 0.75 };
    case 16: return { p1: [0 / 9, 4 / 9, 8 / 9, 9 / 9][i], p2: 0.84, p3: 0.62, p4: 0, p5: 0.75 };
    case 17: return { p1: [0.12, 0.05, 0.08, 0.18][i], p2: [0.65, 0.85, 0.8, 0.5][i], p3: [0.5, 0.62, 0.88, 0.12][i] };
    case 18: return { p1: [0.35, 0.15, 0.65, 0.25][i], p2: [0.65, 0.85, 0.75, 0.35][i] };
    case 19: return { p1: [0.08, 0.03, 0.15, 0.45][i], p2: [0.75, 0.9, 0.65, 0.7][i], p3: [0.75, 0.82, 0.18, 0.85][i] };
    case 20: return { p1: [0.21, 0.28, 0.24, 0.08][i], p2: 0.45, p3: [0.35, 0.48, 0.45, 0.22][i], p4: [0, 0.5, 1, 0][i] };
    case 21: return { p1: [0.65, 0.35, 0.9, 0.2][i], p2: [0.6, 0.75, 0.5, 0.8][i] };
    case 22: return { p1: [0.5, 0.7, 0.8, 0.42][i], p2: 1 / 3, p3: [0.5, 0.65, 0.45, 0.78][i], p4: 2 / 3 };
    case 23: return { p1: [0.65, 0.72, 0.4, 0.55][i], p2: [0.45, 0.55, 0.65, 0.7][i], p3: [0, 0.25, 0.75, 1][i] };
    case 24: return { p1: [1, 0.5, 0.25, 0.75][i], p2: [0.55, 0.45, 0.65, 0.5][i], p3: [0.5, 0.6, 0.4, 0.35][i], p4: [0.35, 0.55, 0.4, 0.5][i] };
    case 25: return { p1: [1, 0.25, 0.5, 0.75][i], p2: [0.25, 0.35, 0.15, 0.2][i], p3: [0.65, 0.7, 0.8, 0.75][i], p4: [0.55, 0.68, 0.72, 0.65][i] };
    case 26: return { p1: [0.3, 0.18, 0.52, 0.4][i], p2: [0.7, 0.85, 0.65, 0.9][i], p3: [1, 0.5, 1, 0.5][i], p4: [0.36, 0, 0.18, 0.72][i] };
    case 27: return { p1: [1 / 3, 2 / 3, 0, 1][i], p2: [0.45, 0.35, 0.6, 0.25][i], p3: [0.65, 0.78, 0.55, 0.5][i], p4: [0.55, 0.62, 0.42, 0.75][i] };
    case 28: return { p1: [0.35, 0.42, 0.28, 0.32][i], p2: [0.5, 0.65, 0.7, 0.55][i], p3: [0.45, 0.62, 0.55, 0.48][i], p4: [0.2, 0.7, 0.8, 0.6][i] };
    case 29: return { p1: [0.6, 0.45, 0.82, 0.35][i], p2: [0.55, 0.4, 0.75, 0.3][i], p3: [0.35, 0.55, 0.68, 0.15][i], p4: [0.5, 0.58, 0.65, 0.45][i], p5: [0.5, 0.6, 0.42, 0.72][i] };
    case 30: return { p1: [0.5, 0.5, 0.5, 0.58][i], p2: [0.5, 0.55, 0.45, 0.85][i], p3: [0, 0.5, 1, 0][i], p4: [0.7, 0.75, 0.65, 1][i] };
    case 90: return { p1: [0.3, 0.5, 0.7, 0.85][i], p2: 0.45, p3: [0.45, 0.55, 0.65, 0.75][i], p4: i === 3 ? 0.4 : 0.08 };
    case 91: return { p1: [0.1, 0.2, 0.35, 0.55][i], p2: 0.55, p3: 0.5, p4: [0.35, 0.55, 0.75, 1][i] };
    case 92: return { p1: [0.2, 0.35, 0.5, 0.75][i], p2: 0.42, p3: 0.35, mode: i === 2 ? 2 : (i === 1 ? 1 : 0) };
    case 93: return { p1: [0.18, 0.32, 0.45, 0.7][i], p2: [1 / 3, 0.467, 1 / 3, 0.733][i], p3: [0.35, 0.45, 0.55, 0.65][i], p4: 0.3, p5: [0.16, 0.3, 0.08, 0.05][i], p6: [0.16, 0.35, 0.05, 0.08][i], mode: i === 2 ? 1 : 0 };
    case 94: return { p1: [2 / 11, 4 / 11, 7 / 11, 9 / 11][i], p2: [0.55, 0.72, 0.6, 0.5][i], p3: [0.65, 0.55, 0.6, 0.7][i] };
    case 95: return { p1: [0.6, 0.4, 0.2, 0.9][i], p2: [0.64, 0.38, 0.2, 0.88][i] };
    default: {
      const n = rawIdx(presetIdx);
      if (n === 0) return { p1: 0.35, p2: 0.45 };
      if (n === 1) return { p1: 0.65, p2: 0.3 };
      if (n === 2) return { p1: 0.8, p2: 0.7 };
      return { p1: 0.5, p2: 0.5 };
    }
  }
}

/** Valores iniciales del motor al elegirlo, espejo de PolymorphicFxChassis::setSlotEngine + preset 0. */
export function fxPickedSlotParams(engine) {
  const e = Math.trunc(Number(engine) || 0);
  const p3 = e === 2 ? 0.8 : e === 1 ? 0.7 : e === 3 ? 0.85 : e === 11 ? 1 : e === 12 ? 0 : (e === 4 || e === 5) ? 0.3 : 0.5;
  const p4 = e === 3 ? 0.1 : e === 1 ? 0.2 : e === 11 ? 0.85 : e === 13 ? 0.57 : (e === 4 || e === 5) ? 0.8 : 0.5;
  const p5 = e === 1 ? 0.15 : e === 13 ? 0.25 : 0.5;
  const mix = (e === 10 || e === 14 || e === 16) ? 0.5 : e === 11 ? 0.45 : (e === 12 || e === 15) ? 0.65 : 1;
  const mode = (e === 2 || e === 3) ? 3 : e === 4 ? 1 : 0;
  return { p3, p4, p5, mix, mode, preset: 0, ...fxFactoryPresetParams(e, 0) };
}
