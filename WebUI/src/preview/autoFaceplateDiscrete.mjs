import {
    buildSegmentedControl as sharedBuildSegmentedControl,
    buildToggleControl as sharedBuildToggleControl,
} from '@abdsynths/shared/modular-bay';
import { paramLabel, choiceLabel } from '../i18n/abdmI18n.mjs';

export const buildSegmentedControl = (instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu) =>
    sharedBuildSegmentedControl(instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu, { paramLabel, choiceLabel });

export const buildToggleControl = (instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu) =>
    sharedBuildToggleControl(instanceId, paramId, def, initialVal, macroIndex, onParamChange, onParamContextMenu, { paramLabel });
