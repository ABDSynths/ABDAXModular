/**
 * @file modularUnifiedBank.mjs
 * @brief Adaptador Zero-Iframe para ABDAXModular sobre openUniversalBankManager y Workspace compartido.
 */

import '@abdsynths/shared/styles/components/modal-dialog.css';
import '@abdsynths/shared/components/BankManager/unifiedBank.css';
import { openUniversalBankManager } from '@abdsynths/shared/components';
import { makeModularOnOpenBackup } from './modularUnifiedBankBackup.mjs';
import { getModelContract } from '@abdsynths/shared/bank-manager-contracts';
import { createWorkspaceStorageDriver } from '@abdsynths/shared/utils/BanksStorage/index.js';
import eurorackCoverUrl from '@abdsynths/shared/assets/models/generic-eurorack.webp';
import {
  classifyBank,
  createFormatImporterRegistry,
  encodeCoverToWebpDataUrl,
  scanWorkspace,
  smartImportFiles,
} from '@abdsynths/bank-manager-workspace';
import {
  MODULAR_BUILT_IN_BANKS,
  MODULAR_SLOT_LIMIT,
  createNewModularBank,
  deleteModularBank,
  exportModularBank,
  exportModularPreset,
  readModularBankPatches,
  saveCurrentRackToBank,
  swapModularUserPresets,
  updateModularUserPreset,
} from './modularBankIoAdapter.mjs';

export function createModularUnifiedBankController({
  getRackState,
  onNotice,
  initialBuiltInId = '',
  driver: customDriver,
  locale = 'es',
} = {}) {
  const modelCatalog = [{
    modelId: 'abd-modular',
    brand: 'ABDSynths',
    modelName: 'ABDModular',
    compatibleModels: ['abd-modular'],
    brandLogoUrl: '',
    modelCoverUrl: eurorackCoverUrl,
  }];
  const scopeModels = ['abd-modular'];
  const driver = customDriver || createWorkspaceStorageDriver();
  const registry = createFormatImporterRegistry();
  const modularContract = getModelContract('abd-modular');

  const builtInBanks = MODULAR_BUILT_IN_BANKS.map((b) => ({
    relPath: `__builtin__/${b.id}`,
    legacyBankId: b.id,
    fixtureUrl: b.fixtureUrl,
    name: b.name,
    modelId: 'abd-modular',
    brand: 'ABDSynths',
    modelName: 'ABDModular',
    slotLimit: MODULAR_SLOT_LIMIT,
    origin: 'official',
    author: 'ABDSynths',
    tags: b.tags,
    presetFormat: 'native',
    isBuiltIn: true,
  }));

  let handle = null;
  const setStatus = (msg) => { handle?.modal?.setStatus?.(msg); };
  const refresh = async () => {
    try {
      handle?.modal?.setWorkspaceData?.(await scanWorkspace({ driver, registry, scopeModels, modelCatalog }));
    } catch (err) {
      setStatus(`Workspace scan error: ${err?.message || 'failed'}`);
    }
  };

  const importFiles = async (files) => {
    const res = await smartImportFiles({ files, driver, registry, modelCatalog, scopeModels, activeModelId: 'abd-modular' });
    await refresh();
    if (res.imported.length === 1 && res.imported[0]?.relPath) await handle?.modal?.selectBank?.(res.imported[0].relPath);
    if (res.summary) setStatus(res.summary);
  };

  const open = () => {
    if (handle) return;
    handle = openUniversalBankManager({
      hostModel: 'abd-modular',
      modelId: 'abd-modular',
      scopeModels,
      bankSlotLimit: MODULAR_SLOT_LIMIT,
      title: 'ABDAXModular — Bank Manager',
      zeroIframe: true,
      lockModel: true,
      hardwareTargets: [],
      hardwareContracts: modularContract ? [modularContract] : [],
      modelCatalog,
      modelCoverUrl: eurorackCoverUrl,
      models: [{ id: 'abd-modular', name: 'ABDSynths — ABDModular' }],
      builtInBanks,
      selectedBankRel: initialBuiltInId ? `__builtin__/${initialBuiltInId}` : undefined,
      getBankPresets: (bank) => readModularBankPatches(driver, bank),
      locale,
      encodeCover: encodeCoverToWebpDataUrl,
      onRefresh: refresh,
      onPickFolder: async () => {
        try { await driver.pickBanksRootDir?.(); await refresh(); } catch { /* cancelled */ }
      },
      onLoadSlot: (preset) => {
        const loader = document.getElementById('rack-mount')?.__abdmLoadPatch;
        const patchObj = preset?.patchData?.patch || preset?.patchData;
        if (loader && patchObj) {
          loader(JSON.stringify(patchObj));
          const msg = `Loaded ${preset?.name || 'patch'}`;
          setStatus(msg);
          onNotice?.(msg, 'success');
        }
      },
      onSaveBank: async () => {
        const bank = handle?.modal?.view?.getSelectedBank?.();
        const rel = await saveCurrentRackToBank({ bank, getRackState, driver, refresh, setStatus });
        if (rel) await handle?.modal?.selectBank?.(rel);
      },
      onNewBank: async () => {
        const rel = await createNewModularBank({ driver, refresh, setStatus });
        if (rel) await handle?.modal?.selectBank?.(rel);
        return rel;
      },
      onDeleteBank: (bank) => deleteModularBank({ bank, driver, refresh, setStatus }),
      onExportBank: (bank, presets) => exportModularBank({ driver, bank, presets, setStatus }),
      onExportPreset: (preset, slotIdx) => exportModularPreset({ preset, slotIdx, setStatus }),
      onEditPreset: (bank, slotIdx, patchUpdate) => updateModularUserPreset({ bank, slotIdx, patchUpdate, driver, refresh, setStatus }),
      onSwapPresets: (bank, fromIdx, toIdx) => swapModularUserPresets({ bank, fromIdx, toIdx, driver, refresh, setStatus }),
      onDropFiles: importFiles,
      onImport: () => new Promise((resolve) => {
        const inp = document.createElement('input');
        inp.type = 'file';
        inp.multiple = true;
        inp.accept = '.zip,.abdbank,.abdmodbank,.json,.abdmod';
        inp.onchange = async () => { await importFiles(inp.files); resolve(); };
        inp.click();
      }),
      onSaveProperties: async (payload, bank) => {
        await classifyBank({
          driver,
          relPath: bank.relPath,
          metadata: { ...payload, modelId: 'abd-modular', brand: 'ABDSynths', modelName: 'ABDModular', kind: bank.kind || 'Banks' },
          moveFile: payload.moveFile,
        });
        await refresh();
      },
      onClassifyUnclassified: async (item, payload) => {
        await classifyBank({
          driver,
          relPath: item.relPath,
          metadata: { ...payload, modelId: 'abd-modular', brand: 'ABDSynths', modelName: 'ABDModular', kind: 'Banks' },
          moveFile: payload.moveFile !== false,
        });
        await refresh();
      },
      onOrganize: async (items) => {
        for (const b of items || []) {
          await classifyBank({
            driver,
            relPath: b.relPath,
            metadata: { modelId: 'abd-modular', brand: 'ABDSynths', modelName: 'ABDModular', kind: b.kind || 'Banks', origin: b.origin || 'User', libraryName: b.libraryName },
            moveFile: true,
          });
        }
        await refresh();
      },
      onClose: () => { handle = null; },
      onOpenBackup: makeModularOnOpenBackup({ driver, scopeModels, modelCatalog, locale, refresh }),
    });
    refresh();
  };

  return {
    open,
    close: () => { if (!handle) return; const h = handle; handle = null; h.close(); },
    isOpen: () => handle !== null,
  };
}

export function openModularUnifiedBankModal(options = {}) {
  const ctrl = createModularUnifiedBankController(options);
  ctrl.open();
  return ctrl;
}
