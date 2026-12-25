import { createModalDialog } from '@abdsynths/shared/components';
import { t } from '../i18n/abdmI18n.mjs';
import { FX_RACK_DEFAULT_TOPOLOGY } from '../io/fxRackPatch.mjs';
import { FX_TOPOLOGIES, fxRackWithTopology } from './fxRackDockModel.mjs';

export const ensureDockHost = () => {
  const found = document.getElementById('fx-rack-dock');
  if (found) return found;
  const host = document.createElement('div');
  host.id = 'fx-rack-dock';
  host.className = 'abdm-fx-rack-dock';
  host.hidden = true;
  const dock = document.querySelector('.abdm-keyboard-dock');
  if (dock?.parentElement) dock.parentElement.insertBefore(host, dock);
  else document.body.append(host);
  return host;
};

export const toolButton = (cls, text, title, onClick) => {
  const btn = document.createElement('button');
  btn.type = 'button';
  btn.className = `abdm-fx-tool ${cls}`;
  btn.textContent = text;
  btn.title = title;
  btn.addEventListener('pointerdown', (e) => e.stopPropagation());
  btn.addEventListener('click', (e) => { e.preventDefault(); e.stopPropagation(); onClick?.(); });
  return btn;
};

export function injectDockTools(root, { blockedBay, onSaveRackPreset, onLoadRackPreset, onCopyRack, onPasteRack, onSaveBayPreset, onLoadBayPreset, onCopyBay, onPasteBay }) {
  const head = root.querySelector('.abd-fx-rack-head');
  if (head) {
    let tools = head.querySelector('.abdm-fx-rack-tools');
    if (!tools) {
      tools = document.createElement('span'); tools.className = 'abdm-fx-rack-tools';
      head.insertBefore(tools, head.querySelector('.abdm-fx-rack-bypass') || head.querySelector('.abd-fx-rack-topo') || head.querySelector('.abd-fx-rack-screw'));
    }
    tools.replaceChildren(
      toolButton('abdm-fx-tool-save', t('fxRack.savePreset'), t('fxRack.savePresetTitle'), () => onSaveRackPreset?.()),
      toolButton('abdm-fx-tool-load', t('fxRack.loadPreset'), t('fxRack.loadPresetTitle'), () => onLoadRackPreset?.()),
      toolButton('abdm-fx-tool-copy', t('fxRack.copyRack'), t('fxRack.copyRackTitle'), () => onCopyRack?.()),
      toolButton('abdm-fx-tool-paste', t('fxRack.pasteRack'), t('fxRack.pasteRackTitle'), () => onPasteRack?.()),
    );
  }
  for (const bay of root.querySelectorAll('.abd-fx-bay')) {
    const idx = Number(bay.dataset.bay);
    if (!Number.isInteger(idx)) continue;
    const empty = bay.classList.contains('is-empty');
    const host = bay.querySelector('.abd-fx-bay-actions') || bay;
    let tools = bay.querySelector('.abdm-fx-bay-tools');
    if (!tools || tools.parentElement !== host) {
      tools?.remove();
      tools = document.createElement('span'); tools.className = 'abdm-fx-bay-tools';
      host.append(tools);
    }
    const btns = [];
    if (!empty) {
      btns.push(toolButton('abdm-fx-bay-save', t('fxRack.saveBay'), t('fxRack.saveBayTitle', { bay: idx + 1 }), () => { if (!blockedBay(idx)) onSaveBayPreset?.(idx); }));
      btns.push(toolButton('abdm-fx-bay-copy', t('fxRack.copyBay'), t('fxRack.copyBayTitle', { bay: idx + 1 }), () => { if (!blockedBay(idx)) onCopyBay?.(idx); }));
    }
    btns.push(toolButton('abdm-fx-bay-load', t('fxRack.loadBay'), t('fxRack.loadBayTitle', { bay: idx + 1 }), () => { if (!blockedBay(idx)) onLoadBayPreset?.(idx); }));
    btns.push(toolButton('abdm-fx-bay-paste', t('fxRack.pasteBay'), t('fxRack.pasteBayTitle', { bay: idx + 1 }), () => { if (!blockedBay(idx)) onPasteBay?.(idx); }));
    tools.replaceChildren(...btns);
  }
}

export function openFxTopologyModal({ getFxRack, ownerId, onChange, getModal, setModal }) {
  const current = Number(getFxRack()?.chassis?.topology ?? FX_RACK_DEFAULT_TOPOLOGY);
  const list = document.createElement('div');
  list.className = 'abdm-fx-topo-list';
  const shell = createModalDialog({
    title: t('fxRack.topologyTitle'), badge: 'FX', size: 'sm', mode: 'modal', width: 'min(420px, 92vw)',
    content: list, onClose: () => { shell.destroy(); if (getModal() === shell) setModal(null); },
  });
  for (const topo of FX_TOPOLOGIES) {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'abdm-fx-topo-item';
    btn.textContent = `${topo.id} · ${topo.label}`;
    btn.toggleAttribute('data-active', topo.id === current);
    btn.addEventListener('click', () => {
      const next = fxRackWithTopology(getFxRack(), ownerId, topo.id);
      if (next) onChange(`fxrack topologia ${topo.id}`, next);
      shell.close();
    });
    list.append(btn);
  }
  getModal()?.close?.();
  setModal(shell);
  shell.open();
}
