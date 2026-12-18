// Node test for src/cube/cubeLogic.js against the native C++ engine (engine/solve_cli).
// Run: npm test   (builds engine/solve_cli.exe with g++ if it is missing)
import test from 'node:test';
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  SOLVED, FACE_CHARS, MOVES, FACELET_GEOM, applyMove, applyMoves, invertSequence, invertMove,
  parseMoves, randomScramble, isSolved, basicFaceletCheck, CENTER_INDEX,
} from '../src/cube/cubeLogic.js';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const engineDir = path.join(root, 'engine');
const cli = path.join(engineDir, process.platform === 'win32' ? 'solve_cli.exe' : 'solve_cli');
if (!existsSync(cli)) {
  const srcs = ['defs', 'cubie', 'coords', 'pruning', 'search', 'validator', 'solve_cli'].map((s) => path.join(engineDir, s + '.cpp'));
  execFileSync('g++', ['-O3', '-std=c++20', '-Wall', '-Wextra', ...srcs, '-o', cli], { stdio: 'inherit' });
}

/** Native reference: scramble lines -> [{facelets, json}] */
function native(lines) {
  const out = execFileSync(cli, ['0'], { input: lines.join('\n') + '\n', encoding: 'utf8', maxBuffer: 1 << 28 });
  return out.trim().split('\n').map((l) => {
    const [facelets, json] = l.split('\t');
    return { facelets, json: JSON.parse(json) };
  });
}

function mulberry32(seed) {
  return () => {
    seed = (seed + 0x6d2b79f5) | 0;
    let t = Math.imul(seed ^ (seed >>> 15), 1 | seed);
    t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
    return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
  };
}

// ---------------------------------------------------------------- 1. mapping vs engine/defs.hpp
test('facelet mapping matches engine/defs.hpp (sticker slots, colours, solved string)', () => {
  const defs = readFileSync(path.join(engineDir, 'defs.hpp'), 'utf8');
  assert.equal(defs.match(/kSolvedFacelets =\s*"([A-Z]{54})"/)[1], SOLVED);

  const idx = (s) => s.replace(/faceletIndex\(Face::([URFDLB]), (\d)\)/g, (_, f, n) => String(FACE_CHARS.indexOf(f) * 9 + Number(n) - 1));
  const block = (name) => {
    const body = defs.match(new RegExp(name + '\\[[^=]*=\\s*\\{([\\s\\S]*?)\\n\\};'))[1];
    return [...idx(body).matchAll(/\{([^{}]+)\}/g)].map((m) => m[1].split(',').map((x) => Number(x.trim())));
  };
  const colours = (name) => {
    const body = defs.match(new RegExp(name + '\\[[^=]*=\\s*\\{([\\s\\S]*?)\\n?\\};'))[1];
    return [...body.matchAll(/\{([^{}]+)\}/g)].map((m) => [...m[1].matchAll(/Face::([URFDLB])/g)].map((x) => x[1]));
  };
  const corners = block('kCornerFacelet');
  const edges = block('kEdgeFacelet');
  const cornerCol = colours('kCornerColor');
  const edgeCol = colours('kEdgeColor');
  assert.equal(corners.length, 8); assert.equal(edges.length, 12);
  assert.equal(cornerCol.length, 8); assert.equal(edgeCol.length, 12);

  const check = (slots, cols) => slots.forEach((slot, s) => {
    const g = slot.map((i) => FACELET_GEOM[i]);
    for (const x of g) assert.deepEqual(x.pos, g[0].pos, `slot ${s}: stickers must share one cubie`);
    assert.equal(new Set(g.map((x) => x.normal.join())).size, slot.length, `slot ${s}: distinct normals`);
    slot.forEach((fi, n) => assert.equal(SOLVED[fi], cols[s][n], `slot ${s} sticker ${n} solved colour`));
  });
  check(corners, cornerCol);
  check(edges, edgeCol);

  // Every facelet belongs to exactly one corner/edge slot or is a centre.
  const used = new Set([...corners.flat(), ...edges.flat(), ...CENTER_INDEX]);
  assert.equal(used.size, 54);
});

// ---------------------------------------------------------------- 2. moves vs native
test('all 18 single moves match the native engine', () => {
  const nat = native(MOVES);
  MOVES.forEach((m, i) => assert.equal(applyMove(SOLVED, m), nat[i].facelets, `move ${m}`));
});

test('every move on a scrambled cube matches the native engine', () => {
  const base = "R U2 F' D L2 B R' U' F2 L";
  const nat = native(MOVES.map((m) => `${base} ${m}`));
  const start = applyMoves(SOLVED, base);
  MOVES.forEach((m, i) => assert.equal(applyMove(start, m), nat[i].facelets, `${base} then ${m}`));
});

test('inverses, half turns and quarter-turn cycles', () => {
  const scr = applyMoves(SOLVED, "F R U' B2 L D");
  for (const f of FACE_CHARS) {
    const m = f, mi = f + "'", m2 = f + '2';
    assert.equal(applyMove(applyMove(scr, m), mi), scr, `${m} ${mi}`);
    assert.equal(applyMove(applyMove(scr, mi), m), scr, `${mi} ${m}`);
    assert.equal(applyMove(applyMove(scr, m), m), applyMove(scr, m2), `${m} ${m} == ${m2}`);
    assert.equal(applyMove(applyMove(scr, m2), m2), scr, `${m2} ${m2}`);
    assert.equal(applyMoves(scr, [m, m, m]), applyMove(scr, mi), `${m}x3 == ${mi}`);
    assert.equal(applyMoves(scr, [m, m, m, m]), scr, `${m}x4`);
    assert.notEqual(applyMove(SOLVED, m), SOLVED);
    assert.equal(basicFaceletCheck(applyMove(SOLVED, m)), null);
  }
  assert.equal(invertMove("R2"), 'R2');
  const seq = parseMoves("R U2 F' D L B'");
  assert.equal(applyMoves(applyMoves(SOLVED, seq), invertSequence(seq)), SOLVED);
});

test("sexy move (R U R' U') x6 returns to solved; x1 matches native", () => {
  const sexy = ['R', 'U', "R'", "U'"];
  let f = SOLVED;
  const states = [];
  for (let i = 0; i < 6; i++) { f = applyMoves(f, sexy); states.push(f); }
  assert.ok(isSolved(f));
  states.slice(0, 5).forEach((s) => assert.ok(!isSolved(s)));
  const nat = native(Array.from({ length: 6 }, (_, i) => Array(i + 1).fill("R U R' U'").join(' ')));
  states.forEach((s, i) => assert.equal(s, nat[i].facelets, `sexy x${i + 1}`));
});

// ---------------------------------------------------------------- 3. random parity + solutions
test('300 random scrambles match native facelets; native solutions solve the JS cube', () => {
  const rand = mulberry32(0xc0be);
  const scrambles = Array.from({ length: 300 }, (_, i) => randomScramble(5 + (i % 26), rand));
  const nat = native(scrambles.map((s) => s.join(' ')));
  scrambles.forEach((s, i) => {
    const js = applyMoves(SOLVED, s);
    assert.equal(js, nat[i].facelets, `scramble ${s.join(' ')}`);
    const r = nat[i].json;
    assert.equal(r.ok, true, 'native solve ok');
    const solved = r.solution ? applyMoves(js, parseMoves(r.solution)) : js;
    assert.ok(isSolved(solved), `solution fails: ${s.join(' ')} -> ${r.solution}`);
  });
});

test('randomScramble never repeats a face consecutively and is parseable', () => {
  const s = randomScramble(200, mulberry32(7));
  assert.equal(s.length, 200);
  for (let i = 1; i < s.length; i++) assert.notEqual(s[i][0], s[i - 1][0]);
  parseMoves(s.join(' '));
});

test('basicFaceletCheck rejects malformed input with explicit messages', () => {
  assert.match(basicFaceletCheck('UUU'), /54 characters/);
  assert.match(basicFaceletCheck('X'.repeat(54)), /Invalid facelet character/);
  assert.match(basicFaceletCheck('U' + SOLVED.slice(1).replace('R', 'U')), /appears|Center/);
  assert.equal(basicFaceletCheck(SOLVED), null);
});

