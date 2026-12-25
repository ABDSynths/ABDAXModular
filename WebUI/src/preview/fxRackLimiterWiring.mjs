// Acciones del limitador del rack FX sobre el modelo y el commit del patch.
import { fxRackLimiterState, fxRackOwnerIdOf, fxRackWithLimiterCeilingDb, fxRackWithLimiterEnabled } from './fxRackDockModel.mjs';

export function createFxRackLimiterWiring({ getModules, getFxRack, commitFxRack } = {}) {
  const ownerId = () => fxRackOwnerIdOf(getModules?.());
  const onToggleFxRackLimiter = () => {
    const current = fxRackLimiterState(getFxRack?.());
    const next = fxRackWithLimiterEnabled(getFxRack?.(), ownerId(), !current.enabled);
    return next ? commitFxRack?.('limitador fx rack', next) : null;
  };
  const onFxRackLimiterCeiling = (db) => {
    const next = fxRackWithLimiterCeilingDb(getFxRack?.(), ownerId(), db);
    return next ? commitFxRack?.('techo limitador fx rack', next, { coalesceKey: 'fxrack.limiter.ceiling' }) : null;
  };
  return { onToggleFxRackLimiter, onFxRackLimiterCeiling };
}
