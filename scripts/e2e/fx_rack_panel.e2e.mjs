/**
 * E2E del panel del rack FX (8.6): aparece solo con fx_rack_io, arranca colapsado,
 * abre y cierra desde el faceplate, elige/quita efectos, enruta y mezcla, aplica bypass
 * por bahia y total, copia/pega bahia y rack, cambia topologia (Serial por defecto),
 * bloquea topologia y duerme bahias 5-8 en Multibus, y repinta rotulos en ES/EN.
 * Uso: node --test scripts/e2e/fx_rack_panel.e2e.mjs
 */
import test, { before, after } from 'node:test';
import assert from 'node:assert/strict';
import { startSession, stopSession, createHelpers, PORTS } from './session.mjs';

const PORT = Number(process.env.ABDM_E2E_PORT_FXRACK_PANEL || PORTS.fxRack);
let session = null;
let page = null;
let helpers = {};
let locale = 'es';
const problems = [];

const dock = () => page.locator('#fx-rack-dock');
const panel = () => page.locator('#fx-rack-dock .abd-fx-rack-chassis');
const faceBtn = () => page.locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-face-btn');
const faceBypassBtn = () => page.locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-bypass-btn');
const bay = (idx) => page.locator(`#fx-rack-dock .abd-fx-bay[data-bay="${idx}"]`);
const panelLimiter = () => page.locator('#fx-rack-dock .abdm-fx-limiter--panel');
const faceLimiter = () => page.locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter--face');
const owner = () => page.evaluate(() => document.getElementById('rack-mount').__abdmModules
  .find((m) => m.moduleId === 'fx_rack_io')?.params ?? null);

const switchLocale = async (next) => {
  if (locale === next) return;
  await page.keyboard.press('Escape');
  await helpers.openMenu(next === 'en' ? 'Edicion' : 'Edit');
  await helpers.clickMenuAction('locale', next);
  const menuLabel = next === 'en' ? 'File' : 'Archivo';
  await page.waitForFunction((label) => [...document.querySelectorAll('.nav-menu-trigger')]
    .some((el) => el.textContent.trim() === label), menuLabel, { timeout: 10000 });
  locale = next;
};

const addFxRackIo = async () => {
  await helpers.openMenu('Rack');
  await helpers.clickMenuAction('addModule');
  const dialog = page.locator('dialog.abd-modal-dialog[open]', { has: page.locator('.mp-panel') });
  await dialog.locator('.mp-card[data-module-id="fx_rack_io"]').first().click();
  await page.waitForSelector('.module-chassis[data-module-id="fx_rack_io"]', { timeout: 10000 });
};

const openTopology = async () => {
  await page.locator('#fx-rack-dock .abd-fx-rack-topo').click();
  const list = page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-list');
  await list.waitFor({ state: 'visible', timeout: 5000 });
  return list;
};

const closeTopology = async () => {
  await page.locator('dialog.abd-modal-dialog[open] .abd-modal-close-btn').first().click();
  await page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-list').waitFor({ state: 'hidden', timeout: 5000 });
};

const activeTopology = () => page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-item[data-active]').textContent();

before(async () => {
  session = await startSession(PORT);
  page = session.page;
  helpers = createHelpers(page);
  page.on('pageerror', (err) => problems.push(`pageerror: ${err.message}`));
  page.on('console', (msg) => {
    if (msg.type() === 'error' && !/Failed to load resource|net::ERR/.test(msg.text())) problems.push(`console: ${msg.text()}`);
  });
});

after(async () => {
  await stopSession(session);
  assert.deepEqual(problems, [], 'sin errores de consola ni excepciones durante la sesion');
});

test('sin fx_rack_io no hay panel; al anadirlo arranca colapsado y el faceplate lo abre y cierra', async () => {
  assert.equal(await dock().isHidden(), true, 'sin dueno el panel esta oculto');
  assert.equal(await page.locator('#fx-rack-dock .abd-fx-rack-chassis').count(), 0, 'sin dueno no se monta el chasis');

  await addFxRackIo();
  await panel().waitFor({ state: 'visible', timeout: 10000 });
  assert.equal(await dock().isHidden(), false, 'con dueno el panel se muestra');
  assert.equal(await page.locator('#fx-rack-dock .abd-fx-rack-body').isHidden(), true, 'arranca colapsado');
  assert.equal((await page.locator('#fx-rack-dock .abd-fx-rack-title').textContent()).trim(), 'EFFECTS RACK');
  assert.equal((await page.locator('#fx-rack-dock .abd-fx-rack-count').textContent()).trim(), '8 × FX');
  assert.equal(await page.locator('#fx-rack-dock .abd-fx-rack-toggle').getAttribute('aria-expanded'), 'false');
  assert.equal((await faceBtn().textContent()).trim(), 'MOSTRAR RACK');
  assert.equal(await faceBtn().getAttribute('aria-expanded'), 'false');

  await faceBtn().click();
  await page.locator('#fx-rack-dock .abd-fx-rack-body').waitFor({ state: 'visible', timeout: 5000 });
  assert.equal(await page.locator('#fx-rack-dock .abd-fx-bay').count(), 8, 'el panel tiene 8 bahias');
  assert.equal((await faceBtn().textContent()).trim(), 'OCULTAR RACK');
  assert.equal(await faceBtn().getAttribute('aria-expanded'), 'true');

  await page.locator('#fx-rack-dock .abd-fx-rack-toggle').click();
  await page.locator('#fx-rack-dock .abd-fx-rack-body').waitFor({ state: 'hidden', timeout: 5000 });
  assert.equal((await faceBtn().textContent()).trim(), 'MOSTRAR RACK');
  await page.locator('#fx-rack-dock .abd-fx-rack-toggle').click();
  await page.locator('#fx-rack-dock .abd-fx-rack-body').waitFor({ state: 'visible', timeout: 5000 });
});

test('bahias: elegir efecto, ruta y mezcla, bypass y quitar con deshacer, y copiar/pegar bahia y rack', async () => {
  await bay(0).locator('.abd-fx-bay-add').click();
  const picker = page.locator('.mcx-rack-picker-popover.is-open');
  await picker.waitFor({ state: 'visible', timeout: 5000 });
  await picker.locator('.mcx-rack-picker-item[data-id="zita"]').click();
  await bay(0).locator('.abd-fx-bay-name').waitFor({ state: 'visible', timeout: 5000 });
  assert.equal((await bay(0).locator('.abd-fx-bay-name').textContent()).trim(), 'Zita Reverb');

  await bay(0).locator('.abd-fx-bay-target').selectOption('1');
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-bay[data-bay="0"] .abd-fx-bay-target')?.value === '1', null, { timeout: 5000 });

  await bay(0).locator('.abd-fx-bay-mix-range').evaluate((el) => { el.value = '40'; el.dispatchEvent(new Event('input', { bubbles: true })); });
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-bay[data-bay="0"] .abd-fx-bay-mix-val')?.textContent === '40%', null, { timeout: 5000 });

  const bypass = bay(0).locator('.abd-fx-btn-bypass');
  await bypass.click();
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-bay[data-bay="0"]')?.classList.contains('is-bypassed'), null, { timeout: 5000 });
  assert.equal((await bay(0).locator('.abd-fx-btn-bypass').textContent()).trim(), 'BYPASS');

  await bay(0).locator('[data-act="remove"]').click();
  await bay(0).locator('.abd-fx-bay-add').waitFor({ state: 'visible', timeout: 5000 });
  await page.keyboard.press('Control+z');
  await bay(0).locator('.abd-fx-bay-name').waitFor({ state: 'visible', timeout: 5000 });
  assert.equal((await bay(0).locator('.abd-fx-bay-name').textContent()).trim(), 'Zita Reverb', 'deshacer devuelve la bahia');

  await bay(0).locator('.abdm-fx-bay-copy').click();
  await bay(4).locator('.abdm-fx-bay-paste').click();
  await bay(4).locator('.abd-fx-bay-name').waitFor({ state: 'visible', timeout: 5000 });
  assert.equal((await bay(4).locator('.abd-fx-bay-name').textContent()).trim(), 'Zita Reverb', 'pegar bahia copia solo esa bahia');

  await page.locator('#fx-rack-dock .abdm-fx-tool-copy').click();
  await bay(0).locator('[data-act="remove"]').click();
  await bay(0).locator('.abd-fx-bay-add').waitFor({ state: 'visible', timeout: 5000 });
  await page.locator('#fx-rack-dock .abdm-fx-tool-paste').click();
  await bay(0).locator('.abd-fx-bay-name').waitFor({ state: 'visible', timeout: 5000 });
  assert.equal((await bay(0).locator('.abd-fx-bay-name').textContent()).trim(), 'Zita Reverb', 'pegar rack restaura todo el rack');
  assert.equal((await bay(4).locator('.abd-fx-bay-name').textContent()).trim(), 'Zita Reverb');
});

test('topologia: Serial por defecto, el modal la cambia y Ctrl+Z la revierte', async () => {
  await openTopology();
  assert.equal(await page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-item').count(), 5, 'hay 5 topologias');
  assert.match(await activeTopology(), /^3 · Serial$/, 'la topologia inicial es Serial');
  await page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-item', { hasText: '0 · Parallel' }).click();
  await page.locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-list').waitFor({ state: 'hidden', timeout: 5000 });

  await openTopology();
  assert.match(await activeTopology(), /^0 · Parallel$/, 'la topologia cambia desde el modal');
  await closeTopology();

  await page.keyboard.press('Control+z');
  await openTopology();
  await page.waitForFunction(() => /^3 · Serial$/.test(
    document.querySelector('dialog.abd-modal-dialog[open] .abdm-fx-topo-item[data-active]')?.textContent?.trim() ?? '',
  ), null, { timeout: 5000 });
  await closeTopology();
});

test('elegir un preset de fabrica en el faceplate aplica sus parametros a la bahia', async () => {
  await bay(0).locator('.abd-fx-bay-thumb[data-act="faceplate"]').click();
  const select = page.locator('dialog.abd-modal-dialog[open] #fx-modal-presets');
  await select.waitFor({ state: 'visible', timeout: 5000 });
  assert.ok(await select.locator('option').count() >= 2, 'el faceplate ofrece presets de fabrica');
  const initial = await page.locator('#fx-faceplate-mount .abd-kit-val').evaluateAll((els) => els.map((el) => el.textContent.trim()));
  assert.ok(initial.includes('2.8s'), `el preset 0 recien elegido debe verse en el faceplate: ${initial.join(', ')}`);
  assert.ok(initial.includes('7.8 kHz'), `el preset 0 recien elegido debe guardar p2=0.45: ${initial.join(', ')}`);
  await select.selectOption('1');
  await page.waitForFunction(() => [...document.querySelectorAll('#fx-faceplate-mount .abd-kit-val')]
    .some((el) => el.textContent.trim() === '4.7s'), null, { timeout: 5000 });
  const vals = await page.locator('#fx-faceplate-mount .abd-kit-val').evaluateAll((els) => els.map((el) => el.textContent.trim()));
  assert.ok(vals.includes('4.7s'), `DECAY del preset 1 (p1=0.65) debe verse en el faceplate: ${vals.join(', ')}`);
  assert.ok(vals.includes('5.5 kHz'), `HF DAMPING del preset 1 (p2=0.30) debe verse en el faceplate: ${vals.join(', ')}`);
  await page.locator('dialog.abd-modal-dialog[open] .abd-modal-close-btn').first().click();
  await select.waitFor({ state: 'hidden', timeout: 5000 });
  await bay(0).locator('.abd-fx-bay-thumb[data-act="faceplate"]').click();
  await select.waitFor({ state: 'visible', timeout: 5000 });
  const reopened = await page.locator('#fx-faceplate-mount .abd-kit-val').evaluateAll((els) => els.map((el) => el.textContent.trim()));
  assert.equal(await select.inputValue(), '1', 'al reabrir sigue elegido el preset 1');
  assert.ok(reopened.includes('4.7s') && reopened.includes('5.5 kHz'), `al reabrir se conservan los parametros aplicados: ${reopened.join(', ')}`);
  await page.locator('dialog.abd-modal-dialog[open] .abd-modal-close-btn').first().click();
  await select.waitFor({ state: 'hidden', timeout: 5000 });
});

test('bypass total desde panel y faceplate; Multibus bloquea topologia y duerme bahias 5 a 8', async () => {
  await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').click();
  await page.waitForFunction(() => Number(document.getElementById('rack-mount').__abdmModules
    .find((m) => m.moduleId === 'fx_rack_io')?.params?.bypass) === 1, null, { timeout: 5000 });
  assert.equal(await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').getAttribute('aria-pressed'), 'true');
  assert.equal(await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').evaluate((el) => el.classList.contains('is-on')), true);
  assert.equal(await faceBypassBtn().getAttribute('aria-pressed'), 'true');
  assert.equal(await faceBypassBtn().evaluate((el) => el.classList.contains('is-on')), true);

  await faceBypassBtn().click();
  await page.waitForFunction(() => Number(document.getElementById('rack-mount').__abdmModules
    .find((m) => m.moduleId === 'fx_rack_io')?.params?.bypass) === 0, null, { timeout: 5000 });
  assert.equal(await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').getAttribute('aria-pressed'), 'false');

  const modeBtn = page.locator('.module-chassis[data-module-id="fx_rack_io"] [data-param-id$=":mode"] button.ui-btn');
  await modeBtn.click();
  await page.waitForFunction(() => Number(document.getElementById('rack-mount').__abdmModules
    .find((m) => m.moduleId === 'fx_rack_io')?.params?.mode) === 1, null, { timeout: 5000 });
  const topo = page.locator('#fx-rack-dock .abd-fx-rack-topo');
  assert.equal(await topo.isDisabled(), true, 'la topologia queda bloqueada en Multibus');
  assert.equal(await topo.evaluate((el) => el.classList.contains('is-locked')), true);
  assert.equal(await topo.getAttribute('aria-disabled'), 'true');
  const dormant = page.locator('#fx-rack-dock .abd-fx-bay.is-dormant');
  assert.equal(await dormant.count(), 4, 'las bahias 5 a 8 quedan dormidas');
  assert.deepEqual(await dormant.evaluateAll((els) => els.map((el) => el.dataset.bay)), ['4', '5', '6', '7']);
  assert.deepEqual(await dormant.evaluateAll((els) => els.map((el) => el.dataset.dormantLabel)), Array(4).fill('DORMIDA · MULTIBUS'));
  for (const idx of [0, 1, 2, 3]) {
    assert.equal(await bay(idx).evaluate((el) => el.classList.contains('is-dormant')), false, `bahia ${idx + 1} activa`);
  }

  await modeBtn.click();
  await page.waitForFunction(() => Number(document.getElementById('rack-mount').__abdmModules
    .find((m) => m.moduleId === 'fx_rack_io')?.params?.mode) === 0, null, { timeout: 5000 });
  assert.equal(await topo.isDisabled(), false, 'Loop desbloquea la topologia');
  assert.equal(await page.locator('#fx-rack-dock .abd-fx-bay.is-dormant').count(), 0);
});

test('limitador: on/off y techo desde panel y faceplate quedan sincronizados', async () => {
  const pBtn = panelLimiter().locator('.abdm-fx-limiter-btn');
  const fBtn = faceLimiter().locator('.abdm-fx-limiter-btn');
  const pRange = panelLimiter().locator('.abdm-fx-limiter-range');
  const fRange = faceLimiter().locator('.abdm-fx-limiter-range');
  const pVal = panelLimiter().locator('.abdm-fx-limiter-val');
  const fVal = faceLimiter().locator('.abdm-fx-limiter-val');
  await page.waitForFunction(() => document.querySelectorAll('.abdm-fx-limiter').length >= 2, null, { timeout: 5000 });
  assert.equal(await pRange.getAttribute('min'), '-12');
  assert.equal(await pRange.getAttribute('max'), '0');
  assert.equal(await pRange.getAttribute('step'), '0.1');
  assert.equal(await pBtn.getAttribute('aria-pressed'), 'true');
  assert.equal((await pBtn.textContent()).trim(), 'LIMITADOR ON');
  assert.equal(await fBtn.getAttribute('aria-pressed'), 'true');
  assert.equal((await fBtn.textContent()).trim(), 'LIMITADOR ON');
  assert.equal(await pRange.inputValue(), '-0.2');
  assert.equal(await fRange.inputValue(), '-0.2');
  assert.equal((await pVal.textContent()).trim(), '-0.2 dB');
  assert.equal((await fVal.textContent()).trim(), '-0.2 dB');

  const box = await page.locator('.module-chassis[data-module-id="fx_rack_io"]').boundingBox();
  const faceBox = await faceLimiter().boundingBox();
  assert.ok(faceBox.x >= box.x && faceBox.x + faceBox.width <= box.x + box.width && faceBox.y + faceBox.height <= box.y + box.height, 'la tira del limitador cabe en el faceplate');

  await pBtn.click();
  await page.waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter-btn')?.getAttribute('aria-pressed') === 'false', null, { timeout: 5000 });
  assert.equal(await pBtn.getAttribute('aria-pressed'), 'false');
  assert.equal((await pBtn.textContent()).trim(), 'LIMITADOR OFF');
  assert.equal(await fBtn.getAttribute('aria-pressed'), 'false');

  await fBtn.click();
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abdm-fx-limiter-btn')?.getAttribute('aria-pressed') === 'true', null, { timeout: 5000 });
  assert.equal(await pBtn.getAttribute('aria-pressed'), 'true');
  assert.equal(await fBtn.getAttribute('aria-pressed'), 'true');

  await pRange.evaluate((el) => { el.value = '-6.5'; el.dispatchEvent(new Event('input', { bubbles: true })); });
  await page.waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter-range')?.value === '-6.5', null, { timeout: 5000 });
  assert.equal(await pRange.inputValue(), '-6.5');
  assert.equal(await fRange.inputValue(), '-6.5');
  assert.equal((await pVal.textContent()).trim(), '-6.5 dB');
  assert.equal((await fVal.textContent()).trim(), '-6.5 dB');

  await fRange.evaluate((el) => { el.value = '-1.0'; el.dispatchEvent(new Event('input', { bubbles: true })); });
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abdm-fx-limiter-range')?.value === '-1', null, { timeout: 5000 });
  assert.equal((await pVal.textContent()).trim(), '-1.0 dB');
  assert.equal((await fVal.textContent()).trim(), '-1.0 dB');
});

test('los rotulos del panel siguen al idioma ES <-> EN', async () => {
  await page.waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-face-btn')?.textContent?.trim() === 'OCULTAR RACK', null, { timeout: 5000 });
  await switchLocale('en');
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-rack-topo')?.textContent?.trim() === 'TOPOLOGY', null, { timeout: 5000 });
  assert.equal((await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').textContent()).trim(), 'BYPASS ALL');
  assert.equal((await faceBtn().textContent()).trim(), 'HIDE RACK');
  assert.equal((await panelLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITER ON');
  assert.equal((await faceLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITER ON');
  assert.equal((await faceLimiter().locator('.abdm-fx-limiter-cap').textContent()).trim(), 'CEILING');
  assert.equal((await bay(1).locator('.abd-fx-bay-add').textContent()).trim(), '+ BAY 2: ADD EFFECT');

  await switchLocale('es');
  await page.waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-rack-topo')?.textContent?.trim() === 'TOPOLOGÍA', null, { timeout: 5000 });
  assert.equal((await page.locator('#fx-rack-dock .abdm-fx-rack-bypass').textContent()).trim(), 'BYPASS TOTAL');
  assert.equal((await faceBtn().textContent()).trim(), 'OCULTAR RACK');
  assert.equal((await panelLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITADOR ON');
  assert.equal((await faceLimiter().locator('.abdm-fx-limiter-cap').textContent()).trim(), 'TECHO');
  assert.equal((await bay(1).locator('.abd-fx-bay-add').textContent()).trim(), '+ BAHÍA 2: AÑADIR EFECTO');
});
