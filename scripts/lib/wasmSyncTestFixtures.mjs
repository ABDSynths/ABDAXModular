// Fixtures y lectores de ModuleSpecs.gen.h para wasm_sync.test.mjs.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');

export const parseCppEnum = (headerText, enumName) => {
  const re = new RegExp(`enum class ${enumName}\\s*:\\s*std::uint(?:8|16)_t\\s*\\{([\\s\\S]*?)\\};`);
  const m = headerText.match(re);
  assert.ok(m, `No se encontro enum class ${enumName} en ModuleSpecs.gen.h`);
  const entries = new Map();
  for (const line of m[1].split('\n')) {
    const item = line.trim().match(/^([a-z0-9_]+)\s*=\s*(\d+),?$/);
    if (item) entries.set(item[1], Number(item[2]));
  }
  return entries;
};

export const loadAllSpecs = () => {
  const dir = path.join(root, 'specs', 'modules');
  const map = new Map();
  for (const file of fs.readdirSync(dir)) {
    if (!file.endsWith('.module.json')) continue;
    const spec = JSON.parse(fs.readFileSync(path.join(dir, file), 'utf8'));
    map.set(spec.id, spec);
  }
  return map;
};
