import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalog, readPatch } from './export/resolveExportGraph.mjs';
import { exportPatchText, parseAndValidateAbdmod, serializeAbdmod } from '../WebUI/src/io/patchSerializer.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const catalog = loadCatalog(path.join(root, 'specs', 'modules'));
const fixture = readPatch(path.join(root, 'specs', 'fixtures', 'classic_mono_bass.abdmod'));

test('exportPatchText genera .axp XML, .pd y detecta desktop_only con clock_sync', () => {
  const axp = exportPatchText({ patch: fixture, catalog, format: 'axp' });
  assert.equal(axp.ok, true); assert.equal(axp.filename, 'classic-mono-bass.axp'); assert.match(axp.text, /^<patch-1\.0 /);
  const pd = exportPatchText({ patch: fixture, catalog, format: 'pd' });
  assert.equal(pd.ok, true); assert.equal(pd.filename, 'classic-mono-bass.pd'); assert.match(pd.text, /^#N canvas 0 0 800 500 12;/m);
  const desktopPatch = serializeAbdmod({ metadata: { name: 'Clock Test' }, cables: [], modules: [{ instanceId: 'clk1', moduleId: 'clock_sync' }, { instanceId: 'vco1', moduleId: 'vco' }] });
  const blocked = exportPatchText({ patch: desktopPatch, catalog, format: 'axp' });
  assert.equal(blocked.ok, false); assert.equal(blocked.status, 'desktop_only'); assert.equal(blocked.filename, 'clock-test.axp');
  assert.ok(blocked.warnings.some((w) => w.includes('desktop_only')));
  assert.equal(blocked.blocked, false); assert.deepEqual(blocked.omitted, [{ instanceId: 'clk1', moduleId: 'clock_sync' }]); assert.match(blocked.text, /^<patch-1\.0 /);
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
