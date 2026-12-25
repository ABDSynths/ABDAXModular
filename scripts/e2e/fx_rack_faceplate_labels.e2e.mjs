/**
 * E2E de la cara de fx_rack_io: en ES y EN los rotulos de envios y retornos
 * (parametros y jacks) no se recortan ni se solapan entre si ni salen del chasis.
 * Uso: node --test scripts/e2e/fx_rack_faceplate_labels.e2e.mjs
 */
import test, { before, after } from 'node:test';
import assert from 'node:assert/strict';
import { startSession, stopSession, createHelpers } from './session.mjs';

const PORT = Number(process.env.ABDM_E2E_PORT_FXRACK || 5406);
let session = null;
let page = null;
let helpers = {};
let locale = 'es';

before(async () => {
  session = await startSession(PORT);
  page = session.page;
  helpers = createHelpers(page);
});

after(async () => { await stopSession(session); });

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

// Rotulos de envio/retorno: "Envio N"/"Send N", "Retorno N"/"Return N" y jacks "RET nL/R".
const LABEL_RE = /^(env[ií]o|retorno|send|return|ret)\b/i;

const faceplateReport = () => page.evaluate((reSource) => {
  const re = new RegExp(reSource, 'i');
  const chassis = document.querySelector('.module-chassis[data-module-id="fx_rack_io"]');
  const box = chassis.getBoundingClientRect();
  const labels = [...chassis.querySelectorAll('.preview-ctrl__label')]
    .filter((el) => el.offsetParent && re.test(el.textContent.trim()));
  const items = labels.map((el) => {
    const r = el.getBoundingClientRect();
    return {
      text: el.textContent.trim(),
      truncated: el.scrollWidth > el.clientWidth + 1,
      outside: r.left < box.left - 0.5 || r.right > box.right + 0.5
        || r.top < box.top - 0.5 || r.bottom > box.bottom + 0.5,
      rect: { left: r.left, right: r.right, top: r.top, bottom: r.bottom },
    };
  });
  const overlaps = [];
  for (let i = 0; i < items.length; i += 1) {
    for (let j = i + 1; j < items.length; j += 1) {
      const a = items[i].rect;
      const b = items[j].rect;
      const dx = Math.min(a.right, b.right) - Math.max(a.left, b.left);
      const dy = Math.min(a.bottom, b.bottom) - Math.max(a.top, b.top);
      if (dx > 0.5 && dy > 0.5) overlaps.push(`${items[i].text} / ${items[j].text} (${Math.round(dx)}x${Math.round(dy)} px)`);
    }
  }
  return { texts: items.map((it) => it.text), truncated: items.filter((it) => it.truncated).map((it) => it.text), outside: items.filter((it) => it.outside).map((it) => it.text), overlaps };
}, LABEL_RE.source);

const waitForLabel = (text) => page.waitForFunction((expected) => [...document.querySelectorAll('.module-chassis[data-module-id="fx_rack_io"] .preview-ctrl__label')]
  .some((el) => el.textContent.trim() === expected), text, { timeout: 10000 });

test('fx_rack_io en ES y EN: rotulos de envios y retornos sin recorte ni solape', async () => {
  await addFxRackIo();
  await waitForLabel('Envio 1');

  for (const [lang, paramSend, paramReturn, expected] of [
    ['es', 'Envio 1', 'Retorno 4', ['Envio 1', 'Retorno 1', 'Envio 4', 'Retorno 4', 'RET 1L', 'RET 4R']],
    ['en', 'Send 1', 'Return 4', ['Send 1', 'Return 1', 'Send 4', 'Return 4', 'RET 1L', 'RET 4R']],
  ]) {
    await switchLocale(lang);
    await waitForLabel(paramSend);
    await waitForLabel(paramReturn);
    const report = await faceplateReport();
    assert.equal(report.texts.length, 20, `${lang}: deben aparecer 20 rotulos de envio/retorno (vio ${report.texts.join(', ')})`);
    for (const text of expected) assert.ok(report.texts.includes(text), `${lang}: falta el rotulo "${text}"`);
    assert.deepEqual(report.truncated, [], `${lang}: rotulos recortados: ${report.truncated.join(', ')}`);
    assert.deepEqual(report.outside, [], `${lang}: rotulos fuera del chasis: ${report.outside.join(', ')}`);
    assert.deepEqual(report.overlaps, [], `${lang}: rotulos solapados: ${report.overlaps.join(' | ')}`);
  }
});
