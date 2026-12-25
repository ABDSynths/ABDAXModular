/**
 * Pipeline unico de entrada de ficheros: rack, stage y selector "Archivo -> Abrir" pasan por aqui.
 * Un solo sitio decide formato y destino. Con Alt, un .abdmod se suma al rack en vez de sustituirlo.
 * Las modales se cargan en diferido para poder probar el pipeline sin DOM.
 */
import { t } from '../i18n/abdmI18n.mjs';
import { importPchFile } from './pchImportFlow.mjs';
import { detectDropFormat, mergeRackAppend, createPatchLoader } from './fileDropHelpers.mjs';

export { detectDropFormat, mergeRackAppend, createPatchLoader };

const loadImportModal = async () => (await import('../ui/axpImportModal.mjs')).openAxpImportConfirmModal;
const loadBankModal = async () => (await import('../ui/bankManagerModal.mjs')).openBankManagerModal;

export function createFileDropPipeline({ loadPatch, getRackState, specsById, onNotice, onSummary, openImport, openBank, onLoadError, onLoaded } = {}) {
  // Devuelve null cuando no hay flujo para el formato.
  const route = async (format, text, fileName, mode) => {
    if (format === 'abdmod') return { format, patch: await loadPatch?.(text, { fileName, report: false, mode }) };
    if (format === 'bank') {
      const open = openBank ?? await loadBankModal();
      // Sin persistInitial: el banco se abre en memoria y no pisa el guardado hasta confirmarlo.
      await open({ getRackState, onNotice, initialBank: () => text, persistInitial: false });
      return { format };
    }
    if (format === 'axp' || format === 'pd') {
      const open = openImport ?? await loadImportModal();
      open({
        ...(format === 'pd' ? { pdText: text } : { xmlText: text }),
        specsById,
        onNotice,
        onConfirm: (res) => loadPatch?.(JSON.stringify(res.patch), { fileName: 'confirm' }),
      });
      return { format };
    }
    if (format === 'pch') {
      const res = importPchFile(text, fileName, specsById);
      if (!res.ok) return { format, errors: res.errors };
      // El .pch no pasa por modal: se importa directo y el aviso resume lo que ha entrado.
      return { format, patch: await loadPatch?.(res.patchText, { fileName, report: false, mode }), summary: res.summary };
    }
    return null;
  };

  // Un drop puede traer varios ficheros: se carga el primero y se avisa de los ignorados.
  const handleFiles = async (files, { mode = 'replace' } = {}) => {
    const list = Array.from(files ?? []);
    if (!list.length) return false;
    const [first] = list;
    const text = await first.text();
    const res = await route(detectDropFormat(first.name, text), text, first.name, mode);
    let ok = true;
    if (!res) { onNotice?.(t('rack.dropUnsupported', { file: first.name })); ok = false; }
    // loadPatch devuelve { ok:false, errors } cuando el validador rechaza el fichero.
    else if (res.patch && res.patch.ok === false) { onLoadError?.(first.name, res.patch.errors ?? []); ok = false; }
    else if (res.errors) { onLoadError?.(first.name, res.errors); ok = false; }
    else if (res.format === 'abdmod' || res.format === 'pch') onLoaded?.(first.name, mode);
    // El resumen del import va como aviso propio; sin `onSummary` cae al canal de log de siempre.
    if (ok && res?.summary) (onSummary ?? onNotice)?.(res.summary, 'info');
    if (list.length > 1) {
      const rest = list.length - 1;
      onNotice?.(t(rest === 1 ? 'rack.dropBatchOne' : 'rack.dropBatchMany', { file: first.name, n: rest }));
    }
    return ok;
  };

  // Zona de drop. El rack ademas pinta el anillo y reclama el evento para que el stage no repita la carga.
  const bindSurface = (el, ring = false) => {
    if (!el) return () => {};
    const clearRing = () => { el.removeAttribute('data-drop-active'); el.removeAttribute('data-drop-mode'); el.removeAttribute('data-drop-hint'); };
    const onOver = (e) => {
      const append = Boolean(e.altKey);
      // El stage no pinta anillo, pero el gesto con Alt es el mismo: anuncia append y limpia al salir.
      if (!ring) {
        e.preventDefault();
        if (!append) return clearRing();
        el.setAttribute('data-drop-active', 'true');
        el.setAttribute('data-drop-mode', 'append');
        el.setAttribute('data-drop-hint', t('rack.dropAppendHint'));
        return;
      }
      if (!Array.from(e.dataTransfer?.types ?? []).includes('Files')) return;
      e.preventDefault();
      e.stopPropagation();
      e.dataTransfer.dropEffect = append ? 'link' : 'copy';
      el.setAttribute('data-drop-active', 'true');
      el.setAttribute('data-drop-mode', append ? 'append' : 'replace');
      // La etiqueta del anillo se resuelve aqui para que siga al idioma activo.
      if (append) el.setAttribute('data-drop-hint', t('rack.dropAppendHint'));
      else el.removeAttribute('data-drop-hint');
    };
    // Salir hacia un hijo no cierra la zona; solo al abandonar el contenedor.
    const onLeave = (e) => { if (!e.relatedTarget || !el.contains?.(e.relatedTarget)) clearRing(); };
    const onDrop = async (e) => {
      e.preventDefault();
      if (ring) e.stopPropagation();
      const mode = e.altKey ? 'append' : 'replace';
      clearRing();
      await handleFiles(e.dataTransfer?.files, { mode });
    };
    el.addEventListener('dragover', onOver);
    el.addEventListener('dragleave', onLeave);
    el.addEventListener('drop', onDrop);
    return () => {
      el.removeEventListener('dragover', onOver);
      el.removeEventListener('dragleave', onLeave);
      el.removeEventListener('drop', onDrop);
    };
  };

  // Selector "Archivo -> Abrir": no hay modificador al elegir fichero, asi que siempre reemplaza.
  const bindInput = (input) => {
    if (!input) return () => {};
    const onChange = async () => { const files = input.files; input.value = ''; await handleFiles(files); };
    input.addEventListener('change', onChange);
    return () => input.removeEventListener('change', onChange);
  };

  return { handleFiles, bindDropTarget: (el) => bindSurface(el, true), bindStage: (el) => bindSurface(el), bindInput };
}
