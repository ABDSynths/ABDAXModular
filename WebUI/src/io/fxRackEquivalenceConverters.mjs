// Indice de conversores de la tabla 9.7.1.

import { abyssMind, neuronik } from './fxRackEquivalenceConvertCore.mjs';
import { CONVERTERS_A } from './fxRackEquivalenceConvertersA.mjs';
import { CONVERTERS_B } from './fxRackEquivalenceConvertersB.mjs';

const CONVERTERS = Object.freeze({
  ...CONVERTERS_A,
  ...CONVERTERS_B,
  'abyss_mind.fx_slot': abyssMind,
  'neuronik.fx_slot': neuronik,
});

export const getFxRackEquivalenceConverter = (effectKey) => CONVERTERS[effectKey] ?? null;
