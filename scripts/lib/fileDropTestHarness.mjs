// Dobles de prueba del pipeline de entrada de ficheros (sin DOM real).
import { createFileDropPipeline } from '../../WebUI/src/preview/fileDropPipeline.mjs';

export const file = (name, text) => ({ name, text: async () => text });
export const tick = () => new Promise((resolve) => setTimeout(resolve, 0));

// mount falsa: atributos + contains(), lo justo para lo que usa el handler.
export class FakeMount extends EventTarget {
  constructor() { super(); this.attrs = new Map(); this.children = []; }
  setAttribute(name, value) { this.attrs.set(name, String(value)); }
  removeAttribute(name) { this.attrs.delete(name); }
  hasAttribute(name) { return this.attrs.has(name); }
  getAttribute(name) { return this.attrs.has(name) ? this.attrs.get(name) : null; }
  contains(node) { return this.children.includes(node); }
}

export class FakeInput extends EventTarget {
  constructor() { super(); this.files = []; this.value = 'x'; }
}

export const dragEvent = (type, { types = ['Files'], files = [], relatedTarget = null, altKey = false } = {}) => {
  const event = new Event(type, { cancelable: true });
  event.dataTransfer = { types, files, dropEffect: '' };
  event.relatedTarget = relatedTarget;
  event.altKey = altKey;
  event.preventDefault = () => {};
  event.stopPropagation = () => {};
  return event;
};

export const pipelineHarness = (extra = {}) => {
  const calls = { patch: [], bank: [], import: [], notice: [], errors: [], loaded: [], modes: [] };
  const pipeline = createFileDropPipeline({
    loadPatch: (text, opts) => { calls.patch.push([text, opts]); return extra.loadPatchResult; },
    getRackState: () => ({ modules: [] }),
    specsById: new Map(),
    onNotice: (msg) => calls.notice.push(msg),
    openImport: (args) => calls.import.push(args),
    openBank: (args) => calls.bank.push(args),
    onLoadError: (name, errors) => calls.errors.push([name, errors]),
    onLoaded: (name, mode) => { calls.loaded.push(name); calls.modes.push(mode); },
  });
  return { calls, pipeline };
};
