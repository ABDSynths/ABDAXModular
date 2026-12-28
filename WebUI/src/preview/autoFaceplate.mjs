import { createUnitRackShell, createPortSocket } from '@abdsynths/shared/components';
import { renderUiControls, buildPlateVars, moduleDisplayName } from './uiFaceplate.mjs';
import { appendTelemetryWidget } from './uiWidgets.mjs';
import { portLabel, t } from '../i18n/abdmI18n.mjs';
import { el, toNorm, clampVal, fromNorm, formatParamValue, buildTextControl, buildKnobControl } from './autoFaceplateControls.mjs';
import { buildSegmentedControl, buildToggleControl } from './autoFaceplateDiscrete.mjs';
import { createFxRackLimiterControls } from './fxRackLimiterControls.mjs';

export { toNorm, formatParamValue };

export function renderModuleChassis({ spec, instance, macroByParam, onParamChange, onParamContextMenu, onTextParamChange, onRemove, onToggleFxRack, onToggleFxRackBypass, fxRackLimiter, onToggleFxRackLimiter, onFxRackLimiterCeiling }) {
    const hp = spec.metadata.rack.hp;
    const skin = instance.skin ?? spec.ui?.skin ?? spec.metadata.defaultSkin ?? 'inherit';
    const plateVars = buildPlateVars(spec.ui?.plate);
    const hasUi = Boolean(spec.ui?.controls?.length || spec.ui?.layout?.containers?.length);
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

    const { el: chassis, controls, jacks: jacksBay } = createUnitRackShell({
        instanceId: instance.instanceId,
        moduleId: spec.id,
        title: moduleDisplayName(spec),
        hp,
        skin,
        pinned: Boolean(instance.targetRow != null || instance.pinned),
        locked: Boolean(instance.locked),
        bypassed: Boolean(instance.bypassed),
        lockCustomSkin: Boolean(instance.lockCustomSkin),
        plateVars,
        screws: spec.ui?.plate?.screws ?? 4,
        screwStyle: spec.ui?.plate?.screwStyle || 'phillips',
        headerExtras,
        onRemove: typeof onRemove === 'function' ? () => onRemove(instance) : null,
        customFaceplate: hasUi,
        mountJacks: false,
    });

    if (!hasUi) {
        appendTelemetryWidget(spec.id, controls);
        for (const [paramId, def] of Object.entries(spec.params)) {
            if (def.type === 'text') controls.append(buildTextControl(instance.instanceId, paramId, def, instance.textParams?.[paramId], onTextParamChange));
            else if (def.widget === 'segmented' && def.choices?.length >= 2) controls.append(buildSegmentedControl(instance.instanceId, paramId, def, instance.params?.[paramId], macroByParam?.[paramId] || 0, onParamChange, onParamContextMenu));
            else if (def.widget === 'toggle') controls.append(buildToggleControl(instance.instanceId, paramId, def, instance.params?.[paramId], macroByParam?.[paramId] || 0, onParamChange, onParamContextMenu));
            else controls.append(buildKnobControl(instance.instanceId, paramId, def, instance.params?.[paramId], macroByParam?.[paramId] || 0, onParamChange, onParamContextMenu));
        }
    }

    const customPorts = new Set((spec.ui?.controls || []).filter((c) => c.presentation?.component === 'port' && c.bindPort).map((c) => c.bindPort));
    for (const port of spec.ports) {
        if (customPorts.has(port.id)) continue;
        const active = instance.activeJacks?.has(`${instance.instanceId}.${port.id}`);
        const lbl = portLabel(port.label);
        const socket = createPortSocket({
            id: `${instance.instanceId}.${port.id}`,
            direction: port.direction,
            signal: port.type,
            label: lbl,
            title: `${lbl} (${port.direction.toUpperCase()} - ${port.type})`,
            active,
        });
        jacksBay.append(socket.el);
    }

    if (jacksBay.childElementCount) chassis.append(jacksBay);
    if (hasUi) {
        const stage = renderUiControls({ spec, instance, macroByParam, onParamChange, onParamContextMenu, formatParamValue, toNorm, fromNorm, clampVal });
        if (spec.id === 'fx_rack_io') {
            stage.append(createFxRackLimiterControls({
                variant: 'face',
                enabled: fxRackLimiter?.limiterEnabled,
                ceilingDb: fxRackLimiter?.limiterCeilingDb,
                onToggle: onToggleFxRackLimiter,
                onCeiling: onFxRackLimiterCeiling,
            }));
        }
        chassis.append(stage);
    }
    return chassis;
}
