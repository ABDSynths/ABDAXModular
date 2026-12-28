import {
    el,
    safeCssVal,
    safeFontVal,
    renderWidgetBody as sharedRenderWidgetBody,
    appendTelemetryWidget,
} from '@abdsynths/shared/modular-bay';
import { portLabel } from '../i18n/abdmI18n.mjs';

export { el, safeCssVal, safeFontVal, appendTelemetryWidget };

export const renderWidgetBody = (o) => sharedRenderWidgetBody({ ...o, portLabel });
