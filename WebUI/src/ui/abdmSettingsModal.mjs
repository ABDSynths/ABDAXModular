// Adaptador fino: delega en createGlobalSettingsModal de @abdsynths/shared
// (Components/AudioMidiSettings/GlobalSettingsModal.js). No se reimplementa
// GlobalSettingsModal. Conecta SuiteWorkspaceRoot, I18n ES/EN y las 11
// familias THEME_FAMILIES con variante dark/light (listThemeIds = 22 IDs).
import { createGlobalSettingsModal, THEME_FAMILIES, listThemeIds } from '@abdsynths/shared/components';
import { getLocale, setLocale, t } from '../i18n/abdmI18n.mjs';
import { presetDir } from '../io/presetStore.mjs';

const esc = (s) => String(s ?? '').replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/>/g, '&gt;').replace(/"/g, '&quot;');

const initialTheme = () => {
  const scheme = typeof getScheme === 'function' ? getScheme() : 'dark';
  return scheme === 'light' ? 'ms2000-light' : 'ms2000';
};

export function createAbdmSettingsModal({ bridge, getSampleRate, getScheme, onSchemeChange, onNotice, onCommitted } = {}) {
  const themeIds = listThemeIds(); // 11 familias x dark+light = 22 IDs
  const themeByFamily = Object.fromEntries(THEME_FAMILIES.map((f) => [f.family, f]));
  let state = {
    workingDirectory: bridge?.loadLocalSettingsFallback?.()?.workingDirectory ?? '',
    locale: getLocale(),
    colorScheme: typeof getScheme === 'function' ? getScheme() : 'dark',
    themeFamily: initialTheme(),
  };

  const modal = createGlobalSettingsModal({
    id: 'abdm-settings-dialog',
    initialState: { ...state },
    getLocale,
    getThemeFamily: () => state.themeFamily,
    onCommit: (next) => {
      state = { ...state, ...next };
      onCommitted?.(state);
      onNotice?.(t('abdmSettings.savedNotice'));
    },
    onLocaleChange: (loc) => {
      setLocale(loc);
      state.locale = loc;
      onNotice?.(t('abdmSettings.savedNotice'));
    },
    onSchemeChange: (sch) => {
      state.colorScheme = sch;
      state.themeFamily = sch === 'light' ? 'ms2000-light' : 'ms2000';
      onSchemeChange?.(sch);
    },
    onThemeFamilyChange: (tf) => {
      state.themeFamily = tf;
      state.colorScheme = tf.endsWith('-light') ? 'light' : 'dark';
      onSchemeChange?.(state.colorScheme);
    },
    onClose: () => {},
    chooseWorkingDir: () => bridge?.chooseWorkingDir?.(),
    pickBanksRootDir: () => bridge?.pickBanksRootDir?.(),
    getBanksRootDir: () => bridge?.getBanksRootDir?.(),
    bridge,
    getSampleRate,
    getMidiDevices: () => bridge?.getMidiDevices?.() ?? { inputs: [], outputs: [] },
    isNative: () => Boolean(bridge?.isNative),
    onSelectAudioDevice: () => {},
    onSelectSampleRate: () => {},
    onSelectBufferSize: () => {},
    onRefreshMidi: () => bridge?.refreshMidiDevices?.(),
    onSelectMidiInput: () => {},
    renderExtraSections: (s) => {
      const wd = String(s.workingDirectory ?? '');
      return `
        <div class="abdm-settings-field abdm-settings-field--full">
          <span class="abdm-settings-label">${esc(t('abdmSettings.presetDirsSection'))}</span>
          <div class="abdm-settings-row"><span class="abdm-settings-hint">${esc(t('abdmSettings.presetModulesDir'))}: ${esc(presetDir('module', wd) || '-')}</span></div>
          <div class="abdm-settings-row"><span class="abdm-settings-hint">${esc(t('abdmSettings.presetPatchesDir'))}: ${esc(presetDir('patch', wd) || '-')}</span></div>
        </div>`;
    },
  });

  const shell = modal.getDialogShell?.();
  const isOpen = () => Boolean(shell?.isOpen?.());

  return {
    open: () => modal.open(),
    toggle: () => (isOpen() ? (modal.close?.(), false) : (modal.open(), true)),
    syncFromHost: (next) => modal.syncFromHost(next),
    destroy: () => modal.destroy(),
    getThemeIds: () => themeIds,
    getThemeByFamily: () => themeByFamily,
  };
}
