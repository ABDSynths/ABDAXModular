// Controles del limitador del rack FX: se usan en la cabecera del panel y en el faceplate de fx_rack_io.
import { t } from '../i18n/abdmI18n.mjs';
import { FX_LIMITER_MAX_DB, FX_LIMITER_MIN_DB, fxRackLimiterCeilingDb, fxRackLimiterState } from './fxRackDockModel.mjs';

const formatDb = (db) => `${fxRackLimiterCeilingDb(db).toFixed(1)} dB`;

function applyLimiterState(group, state) {
  const title = t(state.enabled ? 'fxRack.limiterOnTitle' : 'fxRack.limiterOffTitle');
  const btn = group.querySelector('.abdm-fx-limiter-btn');
  if (btn) {
    btn.textContent = t(state.enabled ? 'fxRack.limiterOn' : 'fxRack.limiterOff');
    btn.title = title;
    btn.setAttribute('aria-pressed', String(state.enabled));
    btn.classList.toggle('is-on', state.enabled);
  }
  const cap = group.querySelector('.abdm-fx-limiter-cap');
  if (cap) cap.textContent = t('fxRack.limiterCeilingShort');
  const range = group.querySelector('.abdm-fx-limiter-range');
  if (range) {
    range.value = String(state.ceilingDb);
    const label = t('fxRack.limiterCeilingTitle', { db: state.ceilingDb.toFixed(1) });
    range.title = label;
    range.setAttribute('aria-label', label);
  }
  const value = group.querySelector('.abdm-fx-limiter-val');
  if (value) value.textContent = formatDb(state.ceilingDb);
}

export function syncFxRackLimiterControls(root, chassis) {
  const state = fxRackLimiterState({ chassis });
  if (root?.matches?.('.abdm-fx-limiter')) applyLimiterState(root, state);
  for (const group of root?.querySelectorAll?.('.abdm-fx-limiter') ?? []) applyLimiterState(group, state);
}

export function createFxRackLimiterControls({ variant = 'panel', enabled, ceilingDb, onToggle, onCeiling } = {}) {
  const root = document.createElement('span');
  root.className = `abdm-fx-limiter abdm-fx-limiter--${variant}`;
  const btn = document.createElement('button');
  btn.type = 'button';
  btn.className = 'abdm-fx-limiter-btn';
  btn.addEventListener('pointerdown', (e) => e.stopPropagation());
  btn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); onToggle?.(); });
  const ceil = document.createElement('label');
  ceil.className = 'abdm-fx-limiter-ceil';
  const cap = document.createElement('span');
  cap.className = 'abdm-fx-limiter-cap';
  const range = document.createElement('input');
  range.type = 'range';
  range.className = 'abdm-fx-limiter-range';
  range.min = String(FX_LIMITER_MIN_DB);
  range.max = String(FX_LIMITER_MAX_DB);
  range.step = '0.1';
  range.addEventListener('pointerdown', (e) => e.stopPropagation());
  range.addEventListener('click', (e) => e.stopPropagation());
  range.addEventListener('input', () => {
    const db = fxRackLimiterCeilingDb(range.value);
    applyLimiterState(root, { enabled: btn.getAttribute('aria-pressed') === 'true', ceilingDb: db });
    onCeiling?.(db);
  });
  const value = document.createElement('span');
  value.className = 'abdm-fx-limiter-val';
  ceil.append(cap, range, value);
  root.append(btn, ceil);
  applyLimiterState(root, fxRackLimiterState({ chassis: { limiterEnabled: enabled, limiterCeilingDb: ceilingDb } }));
  return root;
}
