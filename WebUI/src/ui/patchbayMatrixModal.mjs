import { createSemiModularMatrixModal } from '@abdsynths/shared/components';
import { getLocale, onLocaleChange } from '../i18n/abdmI18n.mjs';

const collectPorts = () => {
  const outPorts = [];
  const inPorts = [];
  for (const el of document.querySelectorAll('#rack-mount [data-jack-id]')) {
    const id = el.dataset.jackId;
    if (!id) continue;
    const mod = el.closest('[data-instance-id]');
    const modName = mod?.querySelector('.mod-header__name, .mod-header__title, .mod-title')?.textContent?.trim() || mod?.dataset.instanceId || '';
    const dir = el.dataset.jackDirection === 'out' ? 'out' : 'in';
    const signal = el.dataset.portType || 'audio';
    const port = id.split('.').slice(1).join('.') || id;
    (dir === 'out' ? outPorts : inPorts).push({ id, port, signal, label: `${modName} · ${port}` });
  }
  return { outPorts, inPorts };
};

export function mountAbdmPatchbayMatrix() {
  const btn = document.getElementById('abdm-matrix-btn');
  if (!btn || btn.dataset.matrixBound === '1') return null;
  btn.dataset.matrixBound = '1';

  const getMgr = () => document.getElementById('rack-mount')?.__abdmCableManager || null;
  const modal = createSemiModularMatrixModal({
    title: 'Matriz de Patchbay',
    titleEn: 'Patchbay Matrix',
    size: 'xl',
    mode: 'modeless',
    locale: getLocale(),
    searchable: true,
    verticalHeaders: true,
    showNormRow: false,
    getPorts: collectPorts,
    getActiveCount: () => getMgr()?.cables?.size || 0,
    getConnection: (op, ip) => {
      const mgr = getMgr();
      if (!mgr) return { active: false };
      for (const c of mgr.cables.values()) {
        if (c.fromId === op.id && c.toId === ip.id) return { active: !c.normalled, normalled: Boolean(c.normalled) };
      }
      return { active: false };
    },
    toggleConnection: (op, ip) => {
      const mgr = getMgr();
      if (!mgr) return;
      for (const c of mgr.cables.values()) {
        if (c.fromId === op.id && c.toId === ip.id) { mgr.disconnectCable(c.id); return; }
      }
      mgr.createCable(op.id, ip.id);
    },
    onClearAll: () => {
      const mgr = getMgr();
      if (!mgr) return;
      for (const c of [...mgr.cables.values()]) mgr.disconnectCable(c.id);
    },
  });

  onLocaleChange((loc) => modal.setLocale(loc));
  btn.addEventListener('click', () => (modal.isOpen() ? modal.close() : modal.open()));
  return { refresh: () => modal.sync() };
}
