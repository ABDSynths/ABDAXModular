/* ABDAXModular AudioWorkletProcessor: ejecuta abdm_dsp.wasm en tiempo real. */
const MIDI_OUT_RECORD_BYTES = 32, MIDI_OUT_SLOTS = 64, TEXT_PARAM_BYTES = 1025;
const hashPortId = (id) => {
  const s = String(id || ''); if (!s || s === '*') return 0n;
  let h = 1469598103934665603n;
  for (let i = 0; i < s.length; i++) h = BigInt.asUintN(64, (h ^ BigInt(s.charCodeAt(i) & 0xff)) * 1099511628211n);
  return h;
};
const routeChannel = (r) => (r?.channel == null || r.channel === '' || /^(all|any|omni)$/.test(r.channel)) ? 0 : Math.max(0, Math.min(16, Number(r.channel) || 0));
// El AudioWorklet no tiene TextEncoder: se codifica UTF-8 a mano en el heap.
const writeUtf8 = (heap, ptr, maxBytes, text) => {
  const stop = ptr + maxBytes - 1;
  let out = ptr;
  for (let i = 0; i < text.length && out < stop; i += 1) {
    let cp = text.charCodeAt(i);
    if (cp >= 0xd800 && cp <= 0xdbff && i + 1 < text.length) {
      const lo = text.charCodeAt(i + 1);
      if (lo >= 0xdc00 && lo <= 0xdfff) { cp = 0x10000 + ((cp - 0xd800) << 10) + (lo - 0xdc00); i += 1; }
    }
    if (cp < 0x80) heap[out++] = cp;
    else if (cp < 0x800) { heap[out++] = 0xc0 | (cp >> 6); if (out < stop) heap[out++] = 0x80 | (cp & 0x3f); }
    else if (cp < 0x10000) { heap[out++] = 0xe0 | (cp >> 12); if (out < stop) heap[out++] = 0x80 | ((cp >> 6) & 0x3f); if (out < stop) heap[out++] = 0x80 | (cp & 0x3f); }
    else { heap[out++] = 0xf0 | (cp >> 18); if (out < stop) heap[out++] = 0x80 | ((cp >> 12) & 0x3f); if (out < stop) heap[out++] = 0x80 | ((cp >> 6) & 0x3f); if (out < stop) heap[out++] = 0x80 | (cp & 0x3f); }
  }
  heap[out] = 0;
};
class AbdmWorkletProcessor extends AudioWorkletProcessor {
  constructor() {
    super();
    this.isReady = false; this.wasm = null; this.HEAPU8 = null; this.HEAPU32 = null; this.HEAPF32 = null;
    this.inLPtr = 0; this.inRPtr = 0; this.outLPtr = 0; this.outRPtr = 0; this.scopePtr = 0; this.midiOutPtr = 0;
    this.cpuKeysPtr = 0; this.cpuPctsPtr = 0; this.textParamPtr = 0; this.probeValuePtr = 0; this.probePeakPtr = 0;
    this.probeChannelsPtr = 0; this.signalProbeTarget = null; this.cpuMeterEnabled = false; this.telemetryCounter = 0;
    this.port.onmessage = (e) => this.handleMessage(e.data);
  }
  _views() {
    const buf = this.wasm.memory.buffer;
    if (this.HEAPU8?.buffer !== buf) { this.HEAPU8 = new Uint8Array(buf); this.HEAPU32 = new Uint32Array(buf); this.HEAPF32 = new Float32Array(buf); }
  }
  handleMessage(d) {
    if (!d) return;
    if (d.type === 'INIT_WASM') { this.initWasm(d.binary, d.sampleRate || sampleRate); return; }
    if (!this.isReady || !this.wasm) return;
    const w = this.wasm;
    if (d.type === 'NOTE_ON') w.abdm_note_on?.(d.note | 0, Number(d.velocity ?? 0.85));
    else if (d.type === 'NOTE_OFF') w.abdm_note_off?.(d.note | 0);
    else if (d.type === 'ALL_NOTES_OFF') w.abdm_all_notes_off?.();
    else if (d.type === 'SET_PARAM') w.abdm_set_param?.(d.instanceKey >>> 0, d.paramId >>> 0, Number(d.value ?? 0));
    else if (d.type === 'SET_TRANSPORT') w.abdm_set_transport?.(Number(d.bpm ?? 120), d.playing ? 1 : 0);
    else if (d.type === 'SET_CPU_METER') { this.cpuMeterEnabled = Boolean(d.enabled); w.abdm_set_cpu_meter_enabled?.(this.cpuMeterEnabled ? 1 : 0); }
    else if (d.type === 'SET_MODULE_SAMPLE') this._setModuleSample(w, d);
    else if (d.type === 'SET_TEXT_PARAM') this._setTextParam(w, d);
    else if (d.type === 'SET_MODULE_TUNING') this._setModuleTuning(w, d);
    else if (d.type === 'SET_SIGNAL_PROBE_TARGET') {
      const port = Math.max(0, Number(d.portIndex) | 0), key = Number(d.instanceKey) >>> 0;
      this.signalProbeTarget = key ? { instanceKey: key, portIndex: port, direction: d.direction === 'out' ? 'out' : 'in' } : null;
      if (this.signalProbeTarget) w.abdm_set_signal_probe_target?.(key, port, d.direction === 'out' ? 0 : 1); else w.abdm_clear_target?.();
    } else if (d.type === 'CLEAR_TARGET' || d.type === 'CLEAR_SIGNAL_PROBE_TARGET') { this.signalProbeTarget = null; w.abdm_clear_target?.(); }
    else if (d.type === 'SYNC_GRAPH') this._syncGraph(w, d);
  }
  _syncGraph(w, d) {
    w.abdm_reset_graph_builder?.();
    const keyByInstance = new Map();
    for (const n of (d.nodes || [])) {
      if (n.instanceId) keyByInstance.set(n.instanceId, n.instanceKey >>> 0);
      w.abdm_builder_add_module?.(n.instanceKey >>> 0, (n.moduleIdEnum ?? n.moduleId) >>> 0);
      if (n.bypassed) w.abdm_builder_set_bypassed?.(n.instanceKey >>> 0, 1);
    }
    for (const c of (d.wires || [])) w.abdm_builder_add_wire?.(c.fromKey >>> 0, c.fromPort | 0, c.toKey >>> 0, c.toPort | 0, c.normalled ? 1 : 0);
    const applyRoutes = (bucket, fn) => {
      for (const [id, r] of Object.entries(bucket || {})) { const k = keyByInstance.get(id); if (k && r) fn?.(k, hashPortId(r.portId), routeChannel(r)); }
    };
    applyRoutes(d.routing?.midiInputs, w.abdm_builder_set_midi_route);
    applyRoutes(d.routing?.midiOutputs, w.abdm_builder_set_midi_out_route);
    w.abdm_builder_commit?.((d.audioInKey || 0) >>> 0, (d.audioOutKey || 0) >>> 0);
    if (this.signalProbeTarget) { const p = this.signalProbeTarget; w.abdm_set_signal_probe_target?.(p.instanceKey, p.portIndex, p.direction === 'out' ? 0 : 1); }
    for (const p of (d.params || [])) w.abdm_set_param?.(p.instanceKey >>> 0, p.paramId >>> 0, Number(p.value ?? 0));
    for (const p of (d.textParams || [])) this._setTextParam(w, p);
    const fx = d.fxRack, fxOwner = (fx?.ownerInstanceKey >>> 0) || (fx?.ownerInstanceId ? (keyByInstance.get(fx.ownerInstanceId) ?? 0) : 0);
    this._setFxRack(w, fx, fxOwner);
  }
  _setModuleSample(w, d) {
    if (!w.abdm_set_module_sample || !d.left?.length) return;
    const n = d.left.length | 0, ptrL = w.malloc(n * 4), ptrR = d.right?.length === n ? w.malloc(n * 4) : 0;
    this._views(); this.HEAPF32.set(d.left, ptrL >> 2); if (ptrR) this.HEAPF32.set(d.right, ptrR >> 2);
    w.abdm_set_module_sample(d.instanceKey >>> 0, ptrL, ptrR, n, Number(d.sampleRate || 48000));
    w.free(ptrL); if (ptrR) w.free(ptrR);
  }
  _setModuleTuning(w, d) {
    if (!w.abdm_set_module_tuning) return;
    if (!d.table?.length) { w.abdm_set_module_tuning(d.instanceKey >>> 0, 0, 0); return; }
    const ptr = w.malloc(512); this._views(); this.HEAPF32.set(d.table.subarray(0, 128), ptr >> 2);
    w.abdm_set_module_tuning(d.instanceKey >>> 0, ptr, 128); w.free(ptr);
  }
  _setTextParam(w, d) {
    if (!w.abdm_set_text_param || !this.textParamPtr) return;
    this._views(); writeUtf8(this.HEAPU8, this.textParamPtr, TEXT_PARAM_BYTES, String(d.text ?? ''));
    w.abdm_set_text_param(d.instanceKey >>> 0, d.textParamId >>> 0, this.textParamPtr);
  }
  _setFxRack(w, fxRack, ownerKey) {
    if (!w.abdm_set_fxrack_chassis) return;
    if (!ownerKey || !fxRack?.chassis || typeof fxRack.chassis !== 'object') { w.abdm_set_fxrack_chassis(0, 0); return; }
    const text = JSON.stringify(fxRack.chassis), maxBytes = text.length * 4 + 1, ptr = w.malloc(maxBytes);
    if (!ptr) return;
    this._views(); writeUtf8(this.HEAPU8, ptr, maxBytes, text);
    w.abdm_set_fxrack_chassis(ownerKey >>> 0, ptr); w.free(ptr);
  }
  async initWasm(wasmBinary, sr) {
    try {
    const base = { __cxa_throw: () => {}, _abort_js: () => {}, abort: () => {}, emscripten_notify_memory_growth: () => this._views(),
      emscripten_resize_heap: (req) => { const p = Math.max(1, ((req - (this.HEAPU8?.length || 0) + 65535) / 65536) | 0); try { this.wasm.memory.grow(p); this._views(); return 1; } catch { return 0; } },
      clock_time_get: (_c, _p, pt) => { if (this.wasm?.memory && pt) new DataView(this.wasm.memory.buffer).setBigUint64(pt, BigInt(Math.floor((currentTime || 0) * 1e9)), true); return 0; } };
      const proxy = new Proxy(base, { get: (t, p) => (p in t ? t[p] : () => 0) });
      const compiled = await WebAssembly.compile(wasmBinary);
      const importObj = { env: proxy, wasi_snapshot_preview1: proxy, a: proxy };
      for (const imp of WebAssembly.Module.imports(compiled)) if (!(imp.module in importObj)) importObj[imp.module] = proxy;
      this.wasm = (await WebAssembly.instantiate(compiled, importObj)).exports;
      if (!this.wasm?.memory || typeof this.wasm.abdm_init_engine !== 'function') throw new Error('WASM missing ABDAXModular exports');
      if (this.wasm.__wasm_call_ctors) this.wasm.__wasm_call_ctors(); else this.wasm._initialize?.();
      this._views(); this.wasm.abdm_init_engine(sr || 48000);
      const m = (sz) => this.wasm.malloc(sz);
      this.inLPtr = m(2048); this.inRPtr = m(2048); this.outLPtr = m(2048); this.outRPtr = m(2048);
      this.scopePtr = m(512); this.midiOutPtr = m(MIDI_OUT_RECORD_BYTES * MIDI_OUT_SLOTS);
      this.cpuKeysPtr = m(1024); this.cpuPctsPtr = m(1024);
      this.probeValuePtr = m(4); this.probePeakPtr = m(4); this.probeChannelsPtr = m(4); this.textParamPtr = m(TEXT_PARAM_BYTES);
      this._views(); this.isReady = true;
      this.port.postMessage({ type: 'WASM_READY', sampleRate: sr || 48000 });
    } catch (err) { this.port.postMessage({ type: 'WASM_ERROR', message: String(err?.message || err) }); }
  }
  process(inputs, outputs) {
    const out = outputs[0];
    if (!this.isReady || !out || out.length === 0) return true;
    const outL = out[0], outR = out.length > 1 ? out[1] : null, n = outL.length;
    if (n <= 0 || n > 512) return true;
    const extIn = inputs[0], hasIn = extIn && extIn.length > 0 && extIn[0]?.length >= n;
    this._views();
    if (hasIn) { this.HEAPF32.set(extIn[0].subarray(0, n), this.inLPtr >> 2); this.HEAPF32.set((extIn[1] || extIn[0]).subarray(0, n), this.inRPtr >> 2); }
    this.wasm.abdm_process_audio(hasIn ? this.inLPtr : 0, hasIn ? this.inRPtr : 0, this.outLPtr, this.outRPtr, n);
    this._views();
    outL.set(this.HEAPF32.subarray(this.outLPtr >> 2, (this.outLPtr >> 2) + n));
    if (outR) outR.set(this.HEAPF32.subarray(this.outRPtr >> 2, (this.outRPtr >> 2) + n));
    this._drainMidiOut();
    if (++this.telemetryCounter >= 12) this._emitTelemetry(outL, n);
    return true;
  }
  _emitTelemetry(outL, n) {
    this.telemetryCounter = 0;
    const rms = this.wasm.abdm_get_peak_rms ? this.wasm.abdm_get_peak_rms() : 0;
    const scCount = this.wasm.abdm_read_scope ? this.wasm.abdm_read_scope(this.scopePtr, 128) : 0;
    const scope = new Float32Array(scCount > 0 ? scCount : n);
    if (scCount > 0) scope.set(this.HEAPF32.subarray(this.scopePtr >> 2, (this.scopePtr >> 2) + scCount)); else scope.set(outL);
    const msg = { type: 'TELEMETRY', rms, scope };
    if (this.signalProbeTarget && this.wasm.abdm_read_signal_probe) {
      const ok = this.wasm.abdm_read_signal_probe(this.probeValuePtr, this.probePeakPtr, this.probeChannelsPtr);
      this._views();
      const v = this.HEAPF32[this.probeValuePtr >> 2], pk = this.HEAPF32[this.probePeakPtr >> 2], ch = this.HEAPU32[this.probeChannelsPtr >> 2] | 0;
      msg.signalProbe = { value: Number.isFinite(v) ? v : 0, peak: Number.isFinite(pk) ? pk : 0, activeChannels: Math.max(1, Math.min(16, ch || 1)), valid: Boolean(ok) };
    }
    if (this.cpuMeterEnabled && this.wasm.abdm_read_node_cpu) {
      this._views();
      msg.cpuTotal = this.wasm.abdm_get_total_cpu_pct ? this.wasm.abdm_get_total_cpu_pct() : 0;
      const cnt = this.wasm.abdm_read_node_cpu(this.cpuKeysPtr, this.cpuPctsPtr, 256) | 0;
      const u32 = new Uint32Array(this.wasm.memory.buffer, this.cpuKeysPtr, cnt), f32 = new Float32Array(this.wasm.memory.buffer, this.cpuPctsPtr, cnt);
      msg.cpuNodes = Array.from({ length: cnt }, (_, i) => ({ key: u32[i], pct: f32[i] }));
    }
    this.port.postMessage(msg, [scope.buffer]);
  }
  _drainMidiOut() {
    if (!this.midiOutPtr || !this.wasm.abdm_drain_midi_out) return;
    this._views();
    const count = this.wasm.abdm_drain_midi_out(this.midiOutPtr, MIDI_OUT_SLOTS) | 0;
    if (count <= 0) return;
    const view = new DataView(this.wasm.memory.buffer, this.midiOutPtr, count * MIDI_OUT_RECORD_BYTES), events = [];
    for (let i = 0; i < count; i++) {
      const o = i * MIDI_OUT_RECORD_BYTES;
      events.push({ kind: view.getUint8(o), channel: view.getUint8(o + 1), note: view.getInt32(o + 4, true), controller: view.getInt32(o + 8, true), value: view.getFloat32(o + 12, true), portHash: view.getBigUint64(o + 16, true).toString(16), sourceKey: view.getUint32(o + 24, true) });
    }
    this.port.postMessage({ type: 'MIDI_OUT', events });
  }
}
registerProcessor('abdm-worklet-processor', AbdmWorkletProcessor);
