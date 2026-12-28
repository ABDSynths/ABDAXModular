import {
    clamp,
    el,
    toNorm,
    clampVal,
    fromNorm,
    formatParamValue as sharedFormatParamValue,
    buildTextControl as sharedBuildTextControl,
    buildKnobControl as sharedBuildKnobControl,
} from '@abdsynths/shared/modular-bay';
import { paramLabel, choiceLabel } from '../i18n/abdmI18n.mjs';

export { clamp, el, toNorm, clampVal, fromNorm };

export const formatParamValue = (def, val) => sharedFormatParamValue(def, val, choiceLabel);

export const buildTextControl = (instanceId, paramId, def, initialText, onTextParamChange) =>
    sharedBuildTextControl(instanceId, paramId, def, initialText, onTextParamChange, { paramLabel });

export const buildKnobControl = (instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu) =>
    sharedBuildKnobControl(instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu, { paramLabel });
