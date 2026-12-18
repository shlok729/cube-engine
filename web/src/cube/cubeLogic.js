// cubeLogic.js - pure, dependency-free cube model on the canonical 54-char URFDLB facelet string
// (see CLAUDE.md). Moves are derived from 3D geometry with exact integer arithmetic, so there is
// no hand-coded permutation table and no floating point anywhere in the logic.
//
// Coordinates: x = toward R, y = toward U, z = toward F. Each sticker is (cubie position, outward normal).

export const FACE_CHARS = 'URFDLB';
export const SOLVED = 'UUUUUUUUURRRRRRRRRFFFFFFFFFDDDDDDDDDLLLLLLLLLBBBBBBBBB';
export const CENTER_INDEX = [4, 13, 22, 31, 40, 49];
export const FACE_NORMALS = {
  U: [0, 1, 0], R: [1, 0, 0], F: [0, 0, 1], D: [0, -1, 0], L: [-1, 0, 0], B: [0, 0, -1],
};

// Sticker (row, col) -> cubie position, per the layout documented in CLAUDE.md.
const POSITION_OF = {
  U: (r, c) => [c - 1, 1, r - 1],      // row 0 touches B, row 2 touches F, col 0 touches L
  R: (r, c) => [1, 1 - r, 1 - c],      // row 0 touches U, col 0 touches F, col 2 touches B
  F: (r, c) => [c - 1, 1 - r, 1],      // row 0 touches U, col 0 touches L
  D: (r, c) => [c - 1, -1, 1 - r],     // row 0 touches F, row 2 touches B, col 0 touches L
  L: (r, c) => [-1, 1 - r, c - 1],     // row 0 touches U, col 0 touches B, col 2 touches F
  B: (r, c) => [1 - c, 1 - r, -1],     // row 0 touches U, col 0 touches R, col 2 touches L
};

/** Geometry of every facelet index: { face, row, col, pos:[x,y,z], normal:[nx,ny,nz] } */
export const FACELET_GEOM = [];
for (const face of FACE_CHARS) {
  for (let n = 0; n < 9; n++) {
    const row = Math.floor(n / 3);
    const col = n % 3;
    FACELET_GEOM.push({ face, row, col, pos: POSITION_OF[face](row, col), normal: FACE_NORMALS[face] });
  }
}

const key = (p, n) => p.join(',') + '|' + n.join(',');
const INDEX_OF = new Map(FACELET_GEOM.map((g, i) => [key(g.pos, g.normal), i]));

/** Facelet index of the sticker on cubie `pos` facing `normal`, or -1. */
export function faceletAt(pos, normal) {
  const i = INDEX_OF.get(key(pos, normal));
  return i === undefined ? -1 : i;
}

// ---------------------------------------------------------------------------------- moves
export const MOVES = [];
for (const f of FACE_CHARS) MOVES.push(f, f + '2', f + "'");

const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];

// One clockwise quarter turn (looking at the face) = -90 degrees about the outward axis a:
// v' = a(a.v) - (a x v). Exact in integers.
function rotateCW(v, a) {
  const d = dot(a, v);
  const c = cross(a, v);
  return [a[0] * d - c[0], a[1] * d - c[1], a[2] * d - c[2]].map((x) => x + 0); // +0 normalises -0
}

// DEST[face][i] = index that facelet i moves to under one clockwise quarter turn of `face`.
const DEST = {};
for (const face of FACE_CHARS) {
  const a = FACE_NORMALS[face];
  DEST[face] = FACELET_GEOM.map((g, i) => {
    if (dot(a, g.pos) !== 1) return i; // not in the turning layer
    const j = faceletAt(rotateCW(g.pos, a), rotateCW(g.normal, a));
    if (j < 0) throw new Error('cubeLogic: geometry error for facelet ' + i);
    return j;
  });
}

/** Parses a move token into { face, power (1|2|3), turns (1|2|-1 clockwise quarter turns), axis }. */
export function moveSpec(move) {
  if (typeof move !== 'string' || !/^[URFDLB][2']?$/.test(move)) throw new Error(`Invalid move "${move}"`);
  const power = move.length === 1 ? 1 : move[1] === '2' ? 2 : 3;
  return { face: move[0], power, turns: power === 3 ? -1 : power, axis: FACE_NORMALS[move[0]] };
}

/** Parses "R U R' U2" into ['R','U',"R'",'U2']. Throws on an invalid token. */
export function parseMoves(text) {
  const toks = String(text).trim().split(/\s+/).filter(Boolean);
  toks.forEach(moveSpec);
  return toks;
}

export function invertMove(move) {
  const { face, power } = moveSpec(move);
  return face + (power === 1 ? "'" : power === 2 ? '2' : '');
}

export function invertSequence(moves) {
  return moves.slice().reverse().map(invertMove);
}

/** Returns a new facelet string with `move` applied. */
export function applyMove(facelets, move) {
  const { face, power } = moveSpec(move);
  const dest = DEST[face];
  let cur = facelets.split('');
  for (let p = 0; p < power; p++) {
    const next = new Array(54);
    for (let i = 0; i < 54; i++) next[dest[i]] = cur[i];
    cur = next;
  }
  return cur.join('');
}

export function applyMoves(facelets, moves) {
  const list = typeof moves === 'string' ? parseMoves(moves) : moves;
  let f = facelets;
  for (const m of list) f = applyMove(f, m);
  return f;
}

export const isSolved = (facelets) => facelets === SOLVED;

/** Random scramble: never the same face twice in a row, never A B A on an opposite-face axis. */
export function randomScramble(length = 25, rand = Math.random) {
  const axisOf = (f) => FACE_CHARS.indexOf(f) % 3;
  const out = [];
  while (out.length < length) {
    const face = FACE_CHARS[Math.floor(rand() * 6)];
    const last = out.length ? out[out.length - 1][0] : null;
    const prev = out.length > 1 ? out[out.length - 2][0] : null;
    if (face === last) continue;
    if (last && prev && axisOf(face) === axisOf(last) && prev === face) continue;
    out.push(face + ['', '2', "'"][Math.floor(rand() * 3)]);
  }
  return out;
}

/** Local sanity check used by the UI before asking the solver: counts and fixed centres. */
export function basicFaceletCheck(facelets) {
  if (typeof facelets !== 'string' || facelets.length !== 54) return 'Facelet string must be 54 characters.';
  for (const ch of facelets) if (!FACE_CHARS.includes(ch)) return `Invalid facelet character "${ch}".`;
  for (let i = 0; i < 6; i++) {
    if (facelets[CENTER_INDEX[i]] !== FACE_CHARS[i]) return `Center ${CENTER_INDEX[i]} must be ${FACE_CHARS[i]}.`;
  }
  const counts = {};
  for (const ch of facelets) counts[ch] = (counts[ch] || 0) + 1;
  for (const f of FACE_CHARS) if (counts[f] !== 9) return `Colour ${f} appears ${counts[f] || 0} times (needs exactly 9).`;
  return null;
}
