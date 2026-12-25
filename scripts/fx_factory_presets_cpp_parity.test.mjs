// Paridad entre fxFactoryPresetParams (WebUI) y PolymorphicFxChassis::applyPresetToSlot (C++).
// Lee el enum de motores y las tablas del C++; si cualquiera de las dos copias cambia, falla.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { fxFactoryPresetParams } from '../WebUI/src/io/fxFactoryPresets.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const dspDir = path.join(root, 'node_modules', '@abdsynths', 'shared', 'Code', 'DspEffects');
const cpp = fs.readFileSync(path.join(dspDir, 'PolymorphicFxChassisParams.cpp'), 'utf8');
const slotHeader = fs.readFileSync(path.join(dspDir, 'PolymorphicFxSlot.h'), 'utf8');

const enumStart = slotHeader.indexOf('enum class PolymorphicFxEngine');
const enumEnd = slotHeader.indexOf('};', enumStart);
assert.ok(enumStart >= 0 && enumEnd > enumStart, 'no se encontro el enum PolymorphicFxEngine');
const engines = [...slotHeader.slice(enumStart, enumEnd).matchAll(/\b(\w+)\s*=\s*(\d+)/g)]
  .map(([, name, id]) => ({ name, id: Number(id) }))
  .filter(({ name }) => name !== 'Count');
assert.ok(engines.length >= 37, `se esperaban al menos 37 motores, hay ${engines.length}`);

const evalCppExpr = (expr, i, vars) => {
  const js = expr
    .replace(/\b(\d+(?:\.\d+)?)f\b/g, '$1')
    .replace(/==/g, '===')
    .replace(/\b(k\w+)\[i\]/g, 'vars.$1[i]');
  return Function('i', 'vars', `return (${js});`)(i, vars);
};

const parseAssignments = (body) => {
  const vars = {};
  const values = Array.from({ length: 4 }, () => ({}));
  const cleaned = body.replace(/\/\/[^\n]*/g, '');
  for (const raw of cleaned.split(';')) {
    const stmt = raw.replace(/\s+/g, ' ').trim();
    if (!stmt) continue;
    if (stmt.startsWith('static constexpr float')) {
      for (const m of stmt.matchAll(/(\w+)\[4\]\s*\{([^}]*)\}/g)) {
        const list = m[2].split(',').map((v) => v.trim());
        assert.equal(list.length, 4, `${m[1]}: la tabla C++ debe tener 4 valores`);
        vars[m[1]] = list.map((v) => evalCppExpr(v, 0, {}));
      }
      continue;
    }
    const assign = stmt.match(/^st\.(p\d+|mode)\s*=\s*(.+)$/);
    assert.ok(assign, `sentencia C++ no reconocida: ${stmt}`);
    for (let i = 0; i < 4; i++) values[i][assign[1]] = evalCppExpr(assign[2], i, vars);
  }
  return values;
};

const applyBody = cpp.slice(cpp.indexOf('void PolymorphicFxChassis::applyPresetToSlot'));
assert.ok(applyBody.length > 0, 'no se encontro applyPresetToSlot');
const branches = new Map();
for (const m of applyBody.matchAll(/if \(st\.engineType == PolymorphicFxEngine::(\w+)\) \{([\s\S]*?)\n    \}(?=\s*else if)/g)) {
  branches.set(m[1], m[2]);
}
assert.ok(branches.size >= 27, `se esperaban al menos 27 ramas de motor, hay ${branches.size}`);
const engineNames = new Set(engines.map(({ name }) => name));
for (const name of branches.keys()) assert.ok(engineNames.has(name), `rama C++ sin motor en el enum: ${name}`);

const genericSrc = applyBody.slice(applyBody.indexOf('} else if (presetIdx == 0)'));
assert.ok(genericSrc.length > 0, 'no se encontro la tabla generica de applyPresetToSlot');
const parseGeneric = (body) => {
  const out = {};
  for (const m of body.matchAll(/st\.(p\d+|mode)\s*=\s*([^;]+);/g)) out[m[1]] = evalCppExpr(m[2], 0, {});
  return out;
};
const genericByPreset = Array.from({ length: 4 }, () => ({}));
for (const m of genericSrc.matchAll(/presetIdx == (\d+)\)\s*\{([^}]*)\}/g)) {
  genericByPreset[Number(m[1])] = parseGeneric(m[2]);
}
const fallback = genericSrc.match(/else\s*\{([^}]*)\}/);
assert.ok(fallback, 'no se encontro el else generico de applyPresetToSlot');
genericByPreset[3] = parseGeneric(fallback[1]);

test('fxFactoryPresetParams recorre todos los motores y coincide con applyPresetToSlot de C++', () => {
  for (const { name, id } of engines) {
    const expectedByPreset = branches.has(name)
      ? parseAssignments(branches.get(name))
      : genericByPreset.map((v) => ({ ...v }));
    for (let preset = 0; preset < 4; preset++) {
      const label = `${name} (${id}) preset ${preset}`;
      const expected = expectedByPreset[preset];
      const actual = fxFactoryPresetParams(id, preset);
      assert.deepEqual(Object.keys(actual).sort(), Object.keys(expected).sort(), `${label}: claves distintas (JS ${JSON.stringify(actual)} vs C++ ${JSON.stringify(expected)})`);
      for (const key of Object.keys(expected)) {
        assert.ok(Math.abs(actual[key] - expected[key]) < 1e-5, `${label}: ${key} JS=${actual[key]} C++=${expected[key]}`);
      }
    }
  }
});
