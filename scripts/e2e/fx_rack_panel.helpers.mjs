import assert from 'node:assert/strict';

export function createFxRackHelpers(getPage, helpers) {
  let locale = 'es';
  const page = () => getPage();
  const dock = () => page().locator('#fx-rack-dock');
  const panel = () => page().locator('#fx-rack-dock .abd-fx-rack-chassis');
  const faceBtn = () => page().locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-face-btn');
  const faceBypassBtn = () => page().locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-bypass-btn');
  const bay = (idx) => page().locator(`#fx-rack-dock .abd-fx-bay[data-bay="${idx}"]`);
  const panelLimiter = () => page().locator('#fx-rack-dock .abdm-fx-limiter--panel');
  const faceLimiter = () => page().locator('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter--face');

  const switchLocale = async (next) => {
    if (locale === next) return;
    await page().keyboard.press('Escape');
    await helpers().openMenu(next === 'en' ? 'Edicion' : 'Edit');
    await helpers().clickMenuAction('locale', next);
    const menuLabel = next === 'en' ? 'File' : 'Archivo';
    await page().waitForFunction((label) => [...document.querySelectorAll('.nav-menu-trigger')]
      .some((el) => el.textContent.trim() === label), menuLabel, { timeout: 10000 });
    locale = next;
  };

  const addFxRackIo = async () => {
    await helpers().openMenu('Rack');
    await helpers().clickMenuAction('addModule');
    const dialog = page().locator('dialog.abd-modal-dialog[open]', { has: page().locator('.mp-panel') });
    await dialog.locator('.mp-card[data-module-id="fx_rack_io"]').first().click();
    await page().waitForSelector('.module-chassis[data-module-id="fx_rack_io"]', { timeout: 10000 });
  };

  const openTopology = async () => {
    await page().locator('#fx-rack-dock .abd-fx-rack-topo').click();
    const list = page().locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-list');
    await list.waitFor({ state: 'visible', timeout: 5000 });
    return list;
  };

  const closeTopology = async () => {
    await page().locator('dialog.abd-modal-dialog[open] .abd-modal-close-btn').first().click();
    await page().locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-list').waitFor({ state: 'hidden', timeout: 5000 });
  };

  const activeTopology = () => page().locator('dialog.abd-modal-dialog[open] .abdm-fx-topo-item[data-active]').textContent();

  const verifyLimiterSync = async () => {
    const pBtn = panelLimiter().locator('.abdm-fx-limiter-btn');
    const fBtn = faceLimiter().locator('.abdm-fx-limiter-btn');
    const pRange = panelLimiter().locator('.abdm-fx-limiter-range');
    const fRange = faceLimiter().locator('.abdm-fx-limiter-range');
    const pVal = panelLimiter().locator('.abdm-fx-limiter-val');
    const fVal = faceLimiter().locator('.abdm-fx-limiter-val');
    await page().waitForFunction(() => document.querySelectorAll('.abdm-fx-limiter').length >= 2, null, { timeout: 5000 });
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
    const box = await page().locator('.module-chassis[data-module-id="fx_rack_io"]').boundingBox();
    const faceBox = await faceLimiter().boundingBox();
    assert.ok(faceBox.x >= box.x && faceBox.x + faceBox.width <= box.x + box.width && faceBox.y + faceBox.height <= box.y + box.height, 'la tira del limitador cabe en el faceplate');
    await pBtn.click();
    await page().waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter-btn')?.getAttribute('aria-pressed') === 'false', null, { timeout: 5000 });
    assert.equal(await pBtn.getAttribute('aria-pressed'), 'false');
    assert.equal((await pBtn.textContent()).trim(), 'LIMITADOR OFF');
    assert.equal(await fBtn.getAttribute('aria-pressed'), 'false');
    await fBtn.click();
    await page().waitForFunction(() => document.querySelector('#fx-rack-dock .abdm-fx-limiter-btn')?.getAttribute('aria-pressed') === 'true', null, { timeout: 5000 });
    assert.equal(await pBtn.getAttribute('aria-pressed'), 'true');
    assert.equal(await fBtn.getAttribute('aria-pressed'), 'true');
    await pRange.evaluate((el) => { el.value = '-6.5'; el.dispatchEvent(new Event('input', { bubbles: true })); });
    await page().waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-limiter-range')?.value === '-6.5', null, { timeout: 5000 });
    assert.equal(await pRange.inputValue(), '-6.5');
    assert.equal(await fRange.inputValue(), '-6.5');
    assert.equal((await pVal.textContent()).trim(), '-6.5 dB');
    assert.equal((await fVal.textContent()).trim(), '-6.5 dB');
    await fRange.evaluate((el) => { el.value = '-1.0'; el.dispatchEvent(new Event('input', { bubbles: true })); });
    await page().waitForFunction(() => document.querySelector('#fx-rack-dock .abdm-fx-limiter-range')?.value === '-1', null, { timeout: 5000 });
    assert.equal((await pVal.textContent()).trim(), '-1.0 dB');
    assert.equal((await fVal.textContent()).trim(), '-1.0 dB');
  };

  const verifyEsEnLabels = async () => {
    await page().waitForFunction(() => document.querySelector('.module-chassis[data-module-id="fx_rack_io"] .abdm-fx-rack-face-btn')?.textContent?.trim() === 'OCULTAR RACK', null, { timeout: 5000 });
    await switchLocale('en');
    await page().waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-rack-topo')?.textContent?.trim() === 'TOPOLOGY', null, { timeout: 5000 });
    assert.equal((await page().locator('#fx-rack-dock .abdm-fx-rack-bypass').textContent()).trim(), 'BYPASS ALL');
    assert.equal((await faceBtn().textContent()).trim(), 'HIDE RACK');
    assert.equal((await panelLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITER ON');
    assert.equal((await faceLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITER ON');
    assert.equal((await faceLimiter().locator('.abdm-fx-limiter-cap').textContent()).trim(), 'CEILING');
    assert.equal((await bay(1).locator('.abd-fx-bay-add').textContent()).trim(), '+ BAY 2: ADD EFFECT');
    await switchLocale('es');
    await page().waitForFunction(() => document.querySelector('#fx-rack-dock .abd-fx-rack-topo')?.textContent?.trim() === 'TOPOLOGÍA', null, { timeout: 5000 });
    assert.equal((await page().locator('#fx-rack-dock .abdm-fx-rack-bypass').textContent()).trim(), 'BYPASS TOTAL');
    assert.equal((await faceBtn().textContent()).trim(), 'OCULTAR RACK');
    assert.equal((await panelLimiter().locator('.abdm-fx-limiter-btn').textContent()).trim(), 'LIMITADOR ON');
    assert.equal((await faceLimiter().locator('.abdm-fx-limiter-cap').textContent()).trim(), 'TECHO');
    assert.equal((await bay(1).locator('.abd-fx-bay-add').textContent()).trim(), '+ BAHÍA 2: AÑADIR EFECTO');
  };

  return {
    dock, panel, faceBtn, faceBypassBtn, bay,
    addFxRackIo, openTopology, closeTopology, activeTopology,
    verifyLimiterSync, verifyEsEnLabels,
  };
}
