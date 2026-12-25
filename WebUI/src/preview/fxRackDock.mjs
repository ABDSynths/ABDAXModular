// Panel horizontal colapsado del rack FX sobre el teclado (ABDShared 8.6).
// Reutiliza FxRackChassisPanel/FxPickerModal; el estado sigue en app.mjs (fxRack).
import './fxRackDockCSS.css';
// Estilos compartidos del panel, FxPickerModal y el faceplate de efecto (UnitFxShell).
import '@abdsynths/shared/styles/components/unit-kit.css';
import '@abdsynths/shared/styles/components/unit-kit-controls.css';
import '@abdsynths/shared/styles/components/unit-kit-compat.css';
import '@abdsynths/shared/styles/components/fx-faceplates.css';
import '@abdsynths/shared/styles/components/fx-picker.css';
import '@abdsynths/shared/styles/components/cover-popup.css';
import { FxRackChassisPanel } from '@abdsynths/shared/components';
import { getLocale, onLocaleChange, t } from '../i18n/abdmI18n.mjs';
import { createFxRackEffectFaceplates } from './fxRackDockContent.mjs';
import {
  findFxRackOwner, fxRackLimiterState, fxRackOwnerIdOf, fxRackWithBypass, fxRackWithChain, fxRackWithMix,
  fxRackWithPick, fxRackWithRemove, isFxRackMultibus, panelSlotsFromFxRack,
} from './fxRackDockModel.mjs';
import { createFxRackLimiterControls, syncFxRackLimiterControls } from './fxRackLimiterControls.mjs';
import { createFxRackLimiterWiring } from './fxRackLimiterWiring.mjs';
import { ensureDockHost, injectDockTools, openFxTopologyModal } from './fxRackDockTools.mjs';

export function mountFxRackDock({
  getModules, getFxRack, onChange, onToggleBypass,
  onSaveRackPreset, onLoadRackPreset, onCopyRack, onPasteRack,
  onSaveBayPreset, onLoadBayPreset, onCopyBay, onPasteBay,
} = {}) {
  const host = ensureDockHost();
  const effectFaceplates = createFxRackEffectFaceplates({ getModules, getFxRack, onChange, getLocale: () => getLocale() });
  let panel = null;
  let ownerId = null;
  let multibus = false;
  let topologyModal = null;
  const localeOf = () => (getLocale() === 'en' ? 'en' : 'es');
  const limiter = createFxRackLimiterWiring({ getModules, getFxRack, commitFxRack: onChange });

  const isOpen = () => Boolean(panel && !panel.isCollapsed());
  const blockedBay = (bayIdx) => multibus && bayIdx >= 4;

  const bypassed = () => Number(findFxRackOwner(getModules())?.params?.bypass) >= 0.5;

  function updateBypassButtons() {
    const on = bypassed();
    const title = t(on ? 'fxRack.bypassAllOffTitle' : 'fxRack.bypassAllOnTitle');
    const panelBtn = panel?.root?.querySelector('.abdm-fx-rack-bypass');
    if (panelBtn) {
      panelBtn.textContent = t('fxRack.bypassTotal');
      panelBtn.title = title;
      panelBtn.setAttribute('aria-pressed', String(on));
      panelBtn.classList.toggle('is-on', on);
    }
    const label = t('fxRack.bypassTotalShort');
    for (const btn of document.querySelectorAll('.abdm-fx-rack-bypass-btn')) {
      btn.textContent = label;
      btn.title = title;
      btn.setAttribute('aria-pressed', String(on));
      btn.classList.toggle('is-on', on);
    }
  }

  function updateFaceplateButtons() {
    const open = isOpen();
    const label = t(open ? 'fxRack.hide' : 'fxRack.show');
    const title = t(open ? 'fxRack.hideTitle' : 'fxRack.showTitle');
    for (const btn of document.querySelectorAll('.abdm-fx-rack-face-btn')) {
      btn.textContent = label;
      btn.title = title;
      btn.setAttribute('aria-expanded', String(open));
      btn.classList.toggle('is-open', open);
    }
    updateBypassButtons();
    syncFxRackLimiterControls(document, getFxRack()?.chassis ?? null);
  }

  function decorate() {
    if (!panel?.root) return;
    updateBypassButtons();
    panel.root.classList.toggle('is-multibus', multibus);
    const topo = panel.root.querySelector('.abd-fx-rack-topo');
    if (topo) {
      topo.disabled = multibus;
      topo.classList.toggle('is-locked', multibus);
      topo.setAttribute('aria-disabled', String(multibus));
      topo.title = multibus ? t('fxRack.topologyLocked') : t('fxRack.topologyTitle');
    }
    const dormantLabel = t('fxRack.dormant');
    for (const bay of panel.root.querySelectorAll('.abd-fx-bay')) {
      const dormant = multibus && Number(bay.dataset.bay) >= 4;
      bay.classList.toggle('is-dormant', dormant);
      bay.setAttribute('aria-disabled', String(dormant));
      if (dormant) { bay.dataset.dormantLabel = dormantLabel; bay.title = t('fxRack.dormantTitle'); }
      else { delete bay.dataset.dormantLabel; bay.removeAttribute('title'); }
    }
    injectDockTools(panel.root, { blockedBay, onSaveRackPreset, onLoadRackPreset, onCopyRack, onPasteRack, onSaveBayPreset, onLoadBayPreset, onCopyBay, onPasteBay });
  }

  function openTopology() {
    if (multibus || !ownerId) return;
    openFxTopologyModal({ getFxRack, ownerId, onChange, getModal: () => topologyModal, setModal: (m) => { topologyModal = m; } });
  }

  function createPanel() {
    host.replaceChildren();
    panel = new FxRackChassisPanel({
      container: host, orientation: 'horizontal', slotCount: 8, collapsible: true,
      initialCollapsed: true, collapsedLabel: 'EFFECTS RACK',
      locale: localeOf(), inputMode: multibus ? 'multibus' : 'single',
      slots: panelSlotsFromFxRack(getFxRack()),
      onOpenTopology: () => openTopology(),
      onOpenFaceplate: (bayIdx) => { if (!blockedBay(bayIdx)) effectFaceplates.open(bayIdx); },
      onPickEffect: (bayIdx, chosen) => {
        if (blockedBay(bayIdx)) return;
        const next = fxRackWithPick(getFxRack(), ownerId, bayIdx, chosen);
        if (next) onChange(`fxrack bahia ${bayIdx + 1}`, next);
      },
      onRemoveEffect: (bayIdx) => {
        if (blockedBay(bayIdx)) return;
        const next = fxRackWithRemove(getFxRack(), ownerId, bayIdx);
        if (next) onChange(`fxrack quitar ${bayIdx + 1}`, next);
      },
      onToggleBypass: (bayIdx, bypass) => {
        if (blockedBay(bayIdx)) return;
        const next = fxRackWithBypass(getFxRack(), ownerId, bayIdx, bypass);
        if (next) onChange(`fxrack bypass ${bayIdx + 1}`, next);
      },
      onChangeSendTarget: (bayIdx, target) => {
        if (blockedBay(bayIdx)) return;
        const next = fxRackWithChain(getFxRack(), ownerId, bayIdx, target);
        if (next) onChange(`fxrack ruta ${bayIdx + 1}`, next);
      },
      onChangeSlotMix: (bayIdx, mix) => {
        if (blockedBay(bayIdx)) return;
        const next = fxRackWithMix(getFxRack(), ownerId, bayIdx, mix);
        if (next) onChange(`fxrack mezcla ${bayIdx + 1}`, next, { coalesceKey: `fxrack.mix.${bayIdx}` });
      },
      onCollapseChange: () => { decorate(); updateFaceplateButtons(); },
    });
    panel._fxMultibus = multibus;
    const head = panel.root?.querySelector('.abd-fx-rack-head');
    if (head) {
      const bypassBtn = document.createElement('button');
      bypassBtn.type = 'button';
      bypassBtn.className = 'abdm-fx-rack-bypass';
      bypassBtn.textContent = t('fxRack.bypassTotal');
      bypassBtn.setAttribute('aria-pressed', String(bypassed()));
      bypassBtn.addEventListener('pointerdown', (e) => e.stopPropagation());
      bypassBtn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); onToggleBypass?.(); });
      head.insertBefore(bypassBtn, head.querySelector('.abd-fx-rack-topo') || head.querySelector('.abd-fx-rack-screw'));
      const limiterEl = createFxRackLimiterControls({ variant: 'panel', ...fxRackLimiterState(getFxRack()), onToggle: limiter.onToggleFxRackLimiter, onCeiling: limiter.onFxRackLimiterCeiling });
      head.insertBefore(limiterEl, head.querySelector('.abd-fx-rack-topo') || head.querySelector('.abd-fx-rack-screw'));
    }
    const render = panel._render.bind(panel);
    panel._render = () => { render(); decorate(); };
    decorate();
    updateFaceplateButtons();
  }

  function sync() {
    const owner = findFxRackOwner(getModules());
    const nextOwner = owner ? fxRackOwnerIdOf(getModules()) : null;
    const nextMultibus = isFxRackMultibus(getModules());
    if (!nextOwner) {
      if (panel) { panel.destroy(); panel = null; }
      host.replaceChildren();
      host.hidden = true;
      ownerId = null;
      multibus = false;
      effectFaceplates.close();
      topologyModal?.close?.();
      updateFaceplateButtons();
      return;
    }
    const ownerChanged = nextOwner !== ownerId;
    const modeChanged = nextMultibus !== multibus;
    const localeChanged = panel?.locale !== localeOf();
    ownerId = nextOwner;
    multibus = nextMultibus;
    host.hidden = false;
    if (!panel || ownerChanged) { createPanel(); return; }
    if (localeChanged) panel.setLocale(localeOf());
    panel.inputMode = multibus ? 'multibus' : 'single';
    panel._fxMultibus = multibus;
    panel.setSlots(panelSlotsFromFxRack(getFxRack()));
    if (modeChanged || localeChanged) panel._render(); else decorate();
    updateFaceplateButtons();
  }

  function toggle() {
    if (!panel) return false;
    panel.toggle();
    decorate();
    updateFaceplateButtons();
    return isOpen();
  }

  onLocaleChange(() => sync());
  return { sync, toggle, isOpen, getPanel: () => panel };
}
