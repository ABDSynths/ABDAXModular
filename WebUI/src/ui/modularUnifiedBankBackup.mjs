/**
 * @file modularUnifiedBankBackup.mjs
 * @brief Helper de onOpenBackup para ABDAXModular (scopeModels acotado al instrumento).
 * Strictly < 40 lines.
 */

import { openWorkspaceBackupModal } from '@abdsynths/shared/components/BankManager/index.js';
import { createWorkspaceBackup, inspectBackupRestorePlan, applyWorkspaceBackup } from '@abdsynths/bank-manager-workspace';

export function makeModularOnOpenBackup({ driver, scopeModels, modelCatalog, locale, refresh }) {
  return () => openWorkspaceBackupModal({
    banks: [],
    scopeModels,
    models: modelCatalog,
    locale,
    onCreateBackup: ({ selectedModels }) => createWorkspaceBackup({ driver, scopeModels, selectedModels }),
    onInspectBackupPlan: (backupBytes) => inspectBackupRestorePlan({ driver, backupBytes, scopeModels }),
    onApplyBackup: ({ backupBytes, selectedRelPaths, conflictStrategy }) => applyWorkspaceBackup({ driver, backupBytes, selectedRelPaths, conflictStrategy, scopeModels }),
    onRestored: async () => { await refresh(); },
  });
}
