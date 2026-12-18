// Parity check: native solve_cli vs WASM build on 5 scrambles (budget 0 => deterministic first solution).
// Build first:  g++ -O3 -std=c++20 engine/defs.cpp engine/cubie.cpp engine/coords.cpp engine/pruning.cpp \
//                   engine/search.cpp engine/validator.cpp engine/solve_cli.cpp -o engine/solve_cli.exe
//               scripts/build_wasm.ps1
// Run:          node scripts/test_wasm_parity.mjs
import { execFileSync } from 'node:child_process';
import { readFileSync, existsSync } from 'node:fs';
import { fileURLToPath, pathToFileURL } from 'node:url';
import path from 'node:path';
import vm from 'node:vm';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const cli = path.join(root, 'engine', process.platform === 'win32' ? 'solve_cli.exe' : 'solve_cli');
const wasmDir = path.join(root, 'web', 'public', 'wasm');
for (const p of [cli, path.join(wasmDir, 'cube_engine.js'), path.join(wasmDir, 'cube_engine.wasm')]) {
  if (!existsSync(p)) { console.error('missing: ' + p); process.exit(2); }
}

const scrambles = [
  "R U R' U' R' F R2 U' R' U' R U R' F'",
  "U R2 F B R B2 R U2 L B2 R U' D' R2 F R' L B2 U2 F2",
  "F2 L' B D2 R U' F2 L2 B' U2 R D F' L2 U B2 R' D' F",
  "D' B2 R F' U2 L' D B R2 U F2 L D' R' B U2 F L2 U'",
  "L2 U' R B2 D F' U2 R' L D2 B' F R2 U L' D' B2 U F2 R",
];

const nativeOut = execFileSync(cli, ['0'], { input: scrambles.join('\n') + '\n', encoding: 'utf8' })
  .trim().split('\n').map((l) => { const [f, j] = l.split('\t'); return { facelets: f, json: JSON.parse(j) }; });

// The build targets web,worker only, so impersonate a worker for Node and hand over the wasm bytes
// directly (no fetch). Not needed in the browser.
globalThis.WorkerGlobalScope = function WorkerGlobalScope() {};
globalThis.self = globalThis;
globalThis.location = { href: pathToFileURL(path.join(wasmDir, 'cube_engine.js')).href };
globalThis.importScripts = () => {};
vm.runInThisContext(readFileSync(path.join(wasmDir, 'cube_engine.js'), 'utf8'), { filename: 'cube_engine.js' });
const mod = await globalThis.createCubeEngine({
  instantiateWasm: (imports, done) => {
    WebAssembly.instantiate(readFileSync(path.join(wasmDir, 'cube_engine.wasm')), imports).then((r) => done(r.instance, r.module));
    return {};
  },
});
const call = (n, t, a) => JSON.parse(mod.ccall(n, 'string', t, a));

console.log('init:', call('init_tables', [], []));
let failed = 0;
scrambles.forEach((s, i) => {
  const { facelets, json: nat } = nativeOut[i];
  const v = call('validate_cube', ['string'], [facelets]);
  const w = call('solve_cube', ['string', 'number'], [facelets, 0]);
  const keys = ['ok', 'solution', 'moveCount', 'phase1Moves', 'phase2Moves', 'nodesSearched'];
  const same = v.ok && keys.every((k) => nat[k] === w[k]);
  if (!same) failed++;
  console.log(`${same ? 'PASS' : 'FAIL'} #${i + 1} native=${nat.moveCount}mv wasm=${w.moveCount}mv`);
  if (!same) console.log('  native:', nat, '\n  wasm:  ', w, '\n  valid: ', v);
});
const bad = call('validate_cube', ['string'], ['short']);
if (bad.ok) { failed++; console.log('FAIL invalid string accepted'); } else console.log('PASS invalid rejected:', bad.error);
process.exit(failed ? 1 : 0);
