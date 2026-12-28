import { renderModularChassis, toNorm } from '@abdsynths/shared/modular-bay';
import { moduleDisplayName } from './uiFaceplate.mjs';
import { t, paramLabel, choiceLabel, portLabel, getLocale } from '../i18n/abdmI18n.mjs';
import { el, formatParamValue } from './autoFaceplateControls.mjs';
import { createFxRackLimiterControls } from './fxRackLimiterControls.mjs';

export { toNorm, formatParamValue };

export function renderModuleChassis({
    spec,
    instance,
    macroByParam,
    onParamChange,
    onParamContextMenu,
    onTextParamChange,
    onRemove,
    onToggleFxRack,
    onToggleFxRackBypass,
    fxRackLimiter,
    onToggleFxRackLimiter,
    onFxRackLimiterCeiling,
}) {
    const fxRackToggleBtn = spec.id === 'fx_rack_io'
        ? el('button', 'abdm-fx-rack-face-btn', { type: 'button', 'data-act': 'toggle-fx-rack', 'aria-expanded': 'false', title: 'Mostrar u ocultar rack FX' })
        : null;
    if (fxRackToggleBtn) {
        fxRackToggleBtn.textContent = 'RACK';
        fxRackToggleBtn.addEventListener('pointerdown', (e) => e.stopPropagation());
        fxRackToggleBtn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); onToggleFxRack?.(); });
    }
    const fxRackBypassed = Number(instance.params?.bypass) >= 0.5;
    const fxRackBypassBtn = spec.id === 'fx_rack_io'
        ? el('button', 'abdm-fx-rack-bypass-btn', { type: 'button', 'aria-pressed': String(fxRackBypassed), title: t(fxRackBypassed ? 'fxRack.bypassAllOffTitle' : 'fxRack.bypassAllOnTitle') })
        : null;
    if (fxRackBypassBtn) {
        fxRackBypassBtn.textContent = t('fxRack.bypassTotalShort');
        fxRackBypassBtn.classList.toggle('is-on', fxRackBypassed);
        fxRackBypassBtn.addEventListener('pointerdown', (e) => e.stopPropagation());
        fxRackBypassBtn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); onToggleFxRackBypass?.(); });
    }
    const headerExtras = spec.id === 'midi_out'
        ? [el('span', 'preview-midi-led', { title: 'Actividad MIDI saliente', 'aria-label': 'Actividad MIDI saliente' })]
        : [fxRackToggleBtn, fxRackBypassBtn].filter(Boolean);

    return renderModularChassis({
        spec,
        instance,
        macroByParam,
        labels: { moduleName: moduleDisplayName, paramLabel, choiceLabel, portLabel, getLocale },
        headerExtras,
        afterRenderStage: spec.id === 'fx_rack_io'
            ? (stage) => stage.append(createFxRackLimiterControls({
                variant: 'face',
                enabled: fxRackLimiter?.limiterEnabled,
                ceilingDb: fxRackLimiter?.limiterCeilingDb,
                onToggle: onToggleFxRackLimiter,
                onCeiling: onFxRackLimiterCeiling,
            }))
            : null,
        onParamChange,
        onParamContextMenu,
        onTextParamChange,
        onRemove,
    });
}
