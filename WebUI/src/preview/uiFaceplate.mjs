import {
    applyModuleTitles as sharedApplyModuleTitles,
    applySpecLabels as sharedApplySpecLabels,
    buildPlateVars,
    renderUiControls as sharedRenderUiControls,
} from '@abdsynths/shared/modular-bay';
import { t, paramLabel, portLabel } from '../i18n/abdmI18n.mjs';

export { buildPlateVars };

export const moduleDisplayName = (spec) => {
    const key = `moduleNames.${spec.id}`;
    const name = t(key);
    return String(name === key ? spec.metadata.name : name).replace(/^ABD\s+/, '');
};

export const applyModuleTitles = (root, getSpec) => sharedApplyModuleTitles(root, getSpec, moduleDisplayName);

export const applySpecLabels = (root, getSpec) => sharedApplySpecLabels(root, getSpec, { paramLabel, portLabel });

export const renderUiControls = (ctx) => sharedRenderUiControls({ ...ctx, paramLabel, portLabel });
