import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalog, readPatch } from './export/resolveExportGraph.mjs';
import { exportPatchText, parseAndValidateAbdmod, serializeAbdmod, stringifyAbdmod } from '../WebUI/src/io/patchSerializer.mjs';
import { createPatchLoader } from '../WebUI/src/preview/fileDropPipeline.mjs';
import { buildSyncGraphPayload, createInstanceKeyRegistry } from '../WebUI/src/preview/wasmSync.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const catalog = loadCatalog(path.join(root, 'specs', 'modules'));
const fixture = readPatch(path.join(root, 'specs', 'fixtures', 'classic_mono_bass.abdmod'));
const slotOf = (idx, extra = {}) => ({ idx, engine: 0, algoId: 'bypass', name: '', bypass: 0, duck: 0, duckAmt: 0.6, chain: -1, mix: 1, p1: 0.5, p2: 0.5, p3: 0.5, p4: 0.5, p5: 0.5, p6: 0.5, p7: 0.5, p8: 0.5, p9: 0.5, p10: 0.5, p11: 0.5, p12: 0.5, mode: 0, preset: 0, ...extra });
const slots8 = (first = {}) => Array.from({ length: 8 }, (_, i) => slotOf(i, i === 0 ? first : {}));
const fxRackRaw = ({ version = 1, ownerInstanceId = 'fx_rk_1', slots = slots8({ engine: 1, algoId: 'zita', p1: 0.12345 }) } = {}) => ({
  version, ownerInstanceId,
  chassis: { topology: 3, slotCount: 8, limiterEnabled: true, limiterCeilingDb: -0.2, slots },
});
const fxPatch = (fxRack = fxRackRaw()) => ({ format: 'abdmod', schemaVersion: 1, rack: { modules: [{ instanceId: 'fx_rk_1', moduleId: 'fx_rack_io' }] }, cables: [], fxRack });

test('round-trip serializeAbdmod -> stringifyAbdmod -> parseAndValidateAbdmod sobre classic_mono_bass', () => {
  const serialized = serializeAbdmod({ metadata: fixture.metadata, engine: fixture.engine, modules: fixture.rack.modules, cables: fixture.cables, rowWidthHp: fixture.rack.rowWidthHp });
  const text = stringifyAbdmod(serialized);
  assert.ok(text.endsWith('\n'));
  const res = parseAndValidateAbdmod(text, catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(res.patch.format, 'abdmod'); assert.equal(res.patch.schemaVersion, 1);
  assert.equal(res.patch.metadata.name, fixture.metadata.name);
  assert.equal(res.patch.rack.modules.length, fixture.rack.modules.length);
  assert.equal(res.patch.cables.length, fixture.cables.length); assert.equal(res.patch.cables[2].normalled, true);
});

test('parseAndValidateAbdmod rechaza JSON invalido, format erroneo, moduleId desconocido, duplicados, puertos inexistentes y macros con instancia o paramId inexistentes', () => {
  const badJson = parseAndValidateAbdmod('{no-es-json', catalog);
  assert.equal(badJson.ok, false); assert.ok(badJson.errors.length > 0);
  const badFmt = parseAndValidateAbdmod({ ...fixture, format: 'otro' }, catalog);
  assert.equal(badFmt.ok, false); assert.ok(badFmt.errors.some((e) => e.includes('format')));
  const badMod = parseAndValidateAbdmod({ format: 'abdmod', schemaVersion: 1, rack: { modules: [{ instanceId: 'x1', moduleId: 'inexistente' }] }, cables: [] }, catalog);
  assert.equal(badMod.ok, false); assert.ok(badMod.errors.some((e) => e.includes('moduleId')));
  const dupInst = parseAndValidateAbdmod({ format: 'abdmod', schemaVersion: 1, rack: { modules: [{ instanceId: 'dup', moduleId: 'vco' }, { instanceId: 'dup', moduleId: 'vcf' }] }, cables: [] }, catalog);
  assert.equal(dupInst.ok, false); assert.ok(dupInst.errors.some((e) => e.includes('duplicado')));
  // El mismo grafo con el cable correcto sigue validando: lo que falla son los puertos.
  const portPatch = (cables) => ({ format: 'abdmod', schemaVersion: 1, rack: { modules: [{ instanceId: 'v1', moduleId: 'vco' }, { instanceId: 'o1', moduleId: 'audio_out' }] }, cables });
  const goodPorts = parseAndValidateAbdmod(portPatch([{ id: 'c1', from: { instance: 'v1', port: 'out' }, to: { instance: 'o1', port: 'in_l' } }]), catalog);
  assert.equal(goodPorts.ok, true, `el grafo valido debe pasar: ${goodPorts.errors?.join('; ')}`);
  const badPorts = parseAndValidateAbdmod(portPatch([{ id: 'c1', from: { instance: 'v1', port: 'cutoff_cv' }, to: { instance: 'o1', port: 'in_l' } }, { id: 'c2', from: { instance: 'v1', port: 'out' }, to: { instance: 'o1', port: 'nope' } }]), catalog);
  assert.equal(badPorts.ok, false);
  assert.ok(badPorts.errors.some((e) => e.includes('puerto de salida') && e.includes('cutoff_cv')));
  assert.ok(badPorts.errors.some((e) => e.includes('puerto de entrada') && e.includes('nope')));
  const macroPatch = (macros) => ({ format: 'abdmod', schemaVersion: 1, rack: { modules: [{ instanceId: 'v1', moduleId: 'vcf' }] }, cables: [], macros });
  const badMacro = parseAndValidateAbdmod(macroPatch({ macro_1: { instanceId: 'v1', paramId: 'no_existe' } }), catalog);
  assert.equal(badMacro.ok, false); assert.ok(badMacro.errors.some((e) => e.includes('parametro') && e.includes('no_existe')));
  const badMacroInst = parseAndValidateAbdmod(macroPatch({ macro_1: { instanceId: 'fantasma', paramId: 'mode' } }), catalog);
  assert.equal(badMacroInst.ok, false); assert.ok(badMacroInst.errors.some((e) => e.includes('instancia inexistente') && e.includes('fantasma')));
});

test('fxRack: el ejemplo de 8.5.1 sobrevive al guardado y a la carga', () => {
  const saved = serializeAbdmod({ metadata: { name: 'Rack' }, modules: fxPatch().rack.modules, cables: [], fxRack: fxRackRaw() });
  const text = stringifyAbdmod(saved);
  assert.equal(JSON.parse(text).fxRack.ownerInstanceId, 'fx_rk_1');
  const res = parseAndValidateAbdmod(text, catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(res.warnings.length, 0);
  const fx = res.patch.fxRack;
  assert.equal(fx.version, 1); assert.equal(fx.ownerInstanceId, 'fx_rk_1');
  assert.equal(fx.chassis.topology, 3); assert.equal(fx.chassis.slotCount, 8);
  assert.equal(fx.chassis.limiterEnabled, true); assert.equal(fx.chassis.limiterCeilingDb, -0.2);
  assert.equal(fx.chassis.slots.length, 8);
  assert.deepEqual([fx.chassis.slots[0].engine, fx.chassis.slots[0].algoId, fx.chassis.slots[0].p1], [1, 'zita', 0.12345]);
  assert.deepEqual([fx.chassis.slots[1].engine, fx.chassis.slots[1].algoId], [0, 'bypass']);
});

test('app: cargar un patch con fxRack lo aplica y lo entrega en syncGraph', () => {
  const modules = [
    { instanceId: 'lfo1', moduleId: 'lfo', params: { rate: 10 } },
    { instanceId: 'fx_rk_1', moduleId: 'fx_rack_io', params: { mode: 0, dry: 1, bypass: 0 } },
    { instanceId: 'm_out', moduleId: 'audio_out', params: { level: 1 } },
  ];
  const cables = [
    { id: 'c1', from: { instance: 'lfo1', port: 'out' }, to: { instance: 'fx_rk_1', port: 'in_l' } },
    { id: 'c2', from: { instance: 'lfo1', port: 'out' }, to: { instance: 'fx_rk_1', port: 'in_r' } },
    { id: 'c3', from: { instance: 'fx_rk_1', port: 'out_l' }, to: { instance: 'm_out', port: 'in_l' } },
    { id: 'c4', from: { instance: 'fx_rk_1', port: 'out_r' }, to: { instance: 'm_out', port: 'in_r' } },
  ];
  const fxRack = fxRackRaw({ slots: slots8({ engine: 5, algoId: 'tape_sat', p1: 0.85, p4: 0.8 }) });
  const text = stringifyAbdmod(serializeAbdmod({ metadata: { name: 'Rack app' }, modules, cables, fxRack }));
  let state = null;
  const load = createPatchLoader({ parse: parseAndValidateAbdmod, specsById: catalog, applySnapshot: (s) => { state = s; },
    history: { push: () => {} }, snapshot: () => state, notices: { reportLoadFailure: () => {} } });
  const res = load(text, { fileName: 'rack.abdmod' });
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(state.fxRack.ownerInstanceId, 'fx_rk_1');
  assert.equal(state.fxRack.chassis.slots[0].algoId, 'tape_sat');
  const payload = buildSyncGraphPayload({ modules: state.rack.modules, cables: state.cables, specsById: catalog, keyRegistry: createInstanceKeyRegistry(), fxRack: state.fxRack });
  const fxNode = payload.nodes.find((n) => n.instanceId === 'fx_rk_1');
  assert.equal(payload.warnings.length, 0);
  assert.ok(fxNode);
  assert.equal(payload.fxRack.ownerInstanceId, 'fx_rk_1');
  assert.equal(payload.fxRack.ownerInstanceKey, fxNode.instanceKey);
  assert.equal(payload.fxRack.chassis.slots[0].engine, 5);
});

test('fxRack: un patch sin fx_rack_io lo ignora al cargar y lo omite al guardar', () => {
  const raw = fxPatch(); raw.rack.modules = [{ instanceId: 'v1', moduleId: 'vco' }];
  const res = parseAndValidateAbdmod(raw, catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(res.patch.fxRack, undefined);
  const saved = serializeAbdmod({ modules: raw.rack.modules, cables: [], fxRack: fxRackRaw() });
  assert.equal('fxRack' in saved, false);
});

test('fxRack: una version no soportada se ignora con aviso y se omite al guardar', () => {
  const rack = fxRackRaw({ version: 2 });
  const res = parseAndValidateAbdmod(fxPatch(rack), catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(res.patch.fxRack, undefined);
  assert.ok(res.warnings.some((w) => w.includes('version')));
  const saved = serializeAbdmod({ modules: fxPatch().rack.modules, cables: [], fxRack: rack });
  assert.equal('fxRack' in saved, false);
});

test('fxRack: un owner inexistente se ignora con aviso y se omite al guardar', () => {
  const rack = fxRackRaw({ ownerInstanceId: 'fantasma' });
  const res = parseAndValidateAbdmod(fxPatch(rack), catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.equal(res.patch.fxRack, undefined);
  assert.ok(res.warnings.some((w) => w.includes('ownerInstanceId')));
  const saved = serializeAbdmod({ modules: fxPatch().rack.modules, cables: [], fxRack: rack });
  assert.equal('fxRack' in saved, false);
});

test('fxRack: una bahia con algoId o engine desconocido se conserva tal cual, avisa y sigue al guardar', () => {
  const slots = fxRackRaw().chassis.slots;
  slots[1] = slotOf(1, { engine: 1, algoId: 'inventado', p1: 0.9, extra: 'x' });
  slots[2] = slotOf(2, { engine: 4242, algoId: 'bypass', p4: 0.7 });
  const raw = fxPatch(fxRackRaw({ slots }));
  const res = parseAndValidateAbdmod(raw, catalog);
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  const loaded = res.patch.fxRack;
  assert.deepEqual([loaded.chassis.slots[0].engine, loaded.chassis.slots[0].algoId], [1, 'zita']);
  assert.deepEqual(loaded.chassis.slots[1], slots[1]);
  assert.deepEqual(loaded.chassis.slots[2], slots[2]);
  assert.ok(res.warnings.some((w) => w.includes('bahia 2') && w.includes('algoId desconocido') && w.includes('inventado')));
  assert.ok(res.warnings.some((w) => w.includes('bahia 3') && w.includes('engine desconocido') && w.includes('4242')));
  const saveWarnings = [];
  const saved = serializeAbdmod({ modules: raw.rack.modules, cables: [], fxRack: raw.fxRack, warnings: saveWarnings });
  assert.deepEqual(saved.fxRack.chassis.slots[1], slots[1]);
  assert.deepEqual(saved.fxRack.chassis.slots[2], slots[2]);
  assert.deepEqual([saved.fxRack.chassis.slots[0].engine, saved.fxRack.chassis.slots[0].algoId], [1, 'zita']);
  assert.ok(saveWarnings.some((w) => w.includes('bahia 2') && w.includes('inventado')));
  assert.ok(saveWarnings.some((w) => w.includes('bahia 3') && w.includes('4242')));
  assert.deepEqual(JSON.parse(stringifyAbdmod(saved)).fxRack.chassis.slots[1], slots[1]);
});

test('app: cargar un patch con bahia desconocida avisa con la bahia y el valor', () => {
  const slots = fxRackRaw().chassis.slots;
  slots[4] = slotOf(4, { engine: 777, algoId: 'inventado' });
  let state = null; const pushed = [];
  const load = createPatchLoader({ parse: parseAndValidateAbdmod, specsById: catalog, applySnapshot: (s) => { state = s; }, history: { push: () => {} }, snapshot: () => state, notices: { reportLoadFailure: () => {}, push: (n) => pushed.push(n) } });
  const res = load(stringifyAbdmod(fxPatch(fxRackRaw({ slots }))), { fileName: 'rack.abdmod' });
  assert.equal(res.ok, true, `Errores inesperados: ${res.errors?.join('; ')}`);
  assert.deepEqual(state.fxRack.chassis.slots[4], slots[4]);
  assert.ok(pushed.some((n) => n.severity === 'warning' && n.details?.some((d) => d.includes('bahia 5') && d.includes('777') && d.includes('inventado'))));
});

test('exportPatchText genera .axp XML, .pd y detecta desktop_only con clock_sync', () => {
  const axp = exportPatchText({ patch: fixture, catalog, format: 'axp' });
  assert.equal(axp.ok, true); assert.equal(axp.filename, 'classic-mono-bass.axp'); assert.match(axp.text, /^<patch-1\.0 /);
  const pd = exportPatchText({ patch: fixture, catalog, format: 'pd' });
  assert.equal(pd.ok, true); assert.equal(pd.filename, 'classic-mono-bass.pd'); assert.match(pd.text, /^#N canvas 0 0 800 500 12;/m);
  const desktopPatch = serializeAbdmod({ metadata: { name: 'Clock Test' }, cables: [], modules: [{ instanceId: 'clk1', moduleId: 'clock_sync' }, { instanceId: 'vco1', moduleId: 'vco' }] });
  const blocked = exportPatchText({ patch: desktopPatch, catalog, format: 'axp' });
  assert.equal(blocked.ok, false); assert.equal(blocked.status, 'desktop_only'); assert.equal(blocked.filename, 'clock-test.axp');
  assert.ok(blocked.warnings.some((w) => w.includes('desktop_only')));
  // El modulo desktop_only se lista aparte (estructurado) y el .axp si se genera con el VCO.
  assert.equal(blocked.blocked, false); assert.deepEqual(blocked.omitted, [{ instanceId: 'clk1', moduleId: 'clock_sync' }]); assert.match(blocked.text, /^<patch-1\.0 /);
  // 100% incompatible: no se genera texto y se listan todos los omitidos.
  const allDesktop = exportPatchText({ patch: serializeAbdmod({ metadata: { name: 'Solo desktop' }, modules: [{ instanceId: 'clk1', moduleId: 'clock_sync' }], cables: [] }), catalog, format: 'axp' });
  assert.equal(allDesktop.blocked, true); assert.equal(allDesktop.text, ''); assert.deepEqual(allDesktop.omitted, [{ instanceId: 'clk1', moduleId: 'clock_sync' }]);
});

test('WebUI/src/io/* cumple <200 lineas, LF, sin BOM, 0 emojis y 0 imports node:*', () => {
  const dir = path.join(root, 'WebUI', 'src', 'io');
  const files = fs.readdirSync(dir).filter((f) => f.endsWith('.mjs')).sort();
  assert.deepEqual(files, ['abdCustomPack.gen.mjs', 'axolotiLoadEstimator.mjs', 'axpImporter.mjs', 'bankFormat.mjs', 'cableValidate.mjs', 'emitAxp.mjs', 'emitAxpTables.mjs', 'emitPd.mjs', 'fxFactoryPresets.mjs', 'fxRackEquivalence.mjs', 'fxRackEquivalenceConvertCore.mjs', 'fxRackEquivalenceConverters.mjs', 'fxRackEquivalenceConvertersA.mjs', 'fxRackEquivalenceConvertersB.mjs', 'fxRackEquivalenceTable.mjs', 'fxRackPatch.mjs', 'liveRecorder.mjs', 'noticeService.mjs', 'offlineBounce.mjs', 'patchSerializer.mjs', 'pchCables.mjs', 'pchControls.mjs', 'pchImporter.mjs', 'pchInfoPins.mjs', 'pchLosses.mjs', 'pchTables.mjs', 'pdDelayLines.mjs', 'pdFlatten.mjs', 'pdImportParams.mjs', 'pdImporter.mjs', 'pdMathFormulas.mjs', 'pdParse.mjs', 'pdPortGaps.mjs', 'pdRouting.mjs', 'pdTables.mjs', 'pdVerify.mjs', 'presetFiles.mjs', 'presetStore.mjs', 'resolveExport.mjs', 'scalaParser.mjs', 'textParams.mjs', 'wavCodec.mjs']);
  const emojiRe = /[\u{1F000}-\u{1FAFF}\u{2600}-\u{27BF}]/u;
  const nodeRe = /\bnode:(fs|path|process|os|child_process)\b|\bprocess\.|\bwindow\.__JUCE__/u;
  for (const name of files) {
    const buf = fs.readFileSync(path.join(dir, name));
    assert.equal(buf[0] === 0xef, false, `BOM en ${name}`);
    const text = buf.toString('utf8');
    assert.equal(text.includes('\r'), false, `CRLF en ${name}`);
    const lines = text.split('\n').length - (text.endsWith('\n') ? 1 : 0);
    assert.ok(lines < 200, `${name} supera 200 lineas: ${lines}`);
    assert.equal(emojiRe.test(text), false, `Emoji en ${name}`);
    assert.equal(nodeRe.test(text), false, `Dependencia Node o __JUCE__ en ${name}`);
  }
});

test('specs/schema/patch.schema.json es valido y cubre todos los fixtures .abdmod', () => {
  const schema = JSON.parse(fs.readFileSync(path.join(root, 'specs', 'schema', 'patch.schema.json'), 'utf8'));
  assert.equal(schema.properties.format.const, 'abdmod'); assert.equal(schema.properties.schemaVersion.const, 1);
  const fixturesDir = path.join(root, 'specs', 'fixtures');
  for (const name of fs.readdirSync(fixturesDir).filter((f) => f.endsWith('.abdmod'))) {
    const res = parseAndValidateAbdmod(JSON.parse(fs.readFileSync(path.join(fixturesDir, name), 'utf8')), catalog);
    assert.equal(res.ok, true, `${name} invalido: ${res.errors?.join(', ')}`);
  }
});

test('user_sampler exporta a .axp con wave/play fn stereo y atributo fn cuando tiene sampleName', () => {
  const samplerPatch = serializeAbdmod({ metadata: { name: 'Sampler Test' }, modules: [{ instanceId: 'smp1', moduleId: 'user_sampler', sampleName: 'kick.wav' }], cables: [] });
  assert.equal(samplerPatch.rack.modules[0].sampleName, 'kick.wav');
  const axp = exportPatchText({ patch: samplerPatch, catalog, format: 'axp' });
  assert.equal(axp.ok, true); assert.match(axp.text, /type="wave\/play fn stereo"/); assert.match(axp.text, /<file name="fn" fileName="kick\.wav"\/>/);
});
