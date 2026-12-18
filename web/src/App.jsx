import { useCallback, useEffect, useMemo, useRef, useState } from 'react';
import {
  AlertTriangle, CheckCircle2, ChevronLeft, ChevronRight, Loader2, Pause, Play, RotateCcw, Shuffle,
  SkipBack, SkipForward, Zap, Camera, Check,
} from 'lucide-react';
import CubeViewer from './cube/CubeViewer.jsx';
import NetPainter from './components/NetPainter.jsx';
import { SolverClient } from './cube/solverClient.js';
import {
  SOLVED, FACE_CHARS, applyMoves, invertMove, parseMoves, randomScramble, isSolved, basicFaceletCheck,
} from './cube/cubeLogic.js';
import { COLORS, COLOR_NAMES } from './cube/colors.js';

const GITHUB_URL = 'https://github.com/shlok729/cube-engine';
const BUDGETS = [50, 250, 1000];
const BASE_MOVE_MS = 420;

function GithubMark(props) {
  return (
    <svg viewBox="0 0 16 16" width="16" height="16" fill="currentColor" aria-hidden="true" {...props}>
      <path d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82a7.6 7.6 0 0 1 4 0c1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.01 8.01 0 0 0 16 8c0-4.42-3.58-8-8-8Z" />
    </svg>
  );
}

const card = 'rounded-xl border border-slate-800 bg-slate-900/60';
const iconBtn =
  'inline-flex h-9 w-9 items-center justify-center rounded-lg border border-slate-700 bg-slate-800/70 text-slate-200 transition hover:bg-slate-700 disabled:cursor-not-allowed disabled:opacity-35';

function Stat({ label, value, sub }) {
  return (
    <div className="min-w-0 flex-1 px-3 py-1.5">
      <div className="text-[10px] uppercase tracking-wider text-slate-500">{label}</div>
      <div className="truncate font-mono text-sm text-slate-100">
        {value}
        {sub && <span className="ml-1 text-xs text-slate-500">{sub}</span>}
      </div>
    </div>
  );
}

export default function App() {
  // ---- logical cube state: the single source of truth is this 54-char facelet string -----------
  const [facelets, setFacelets] = useState(SOLVED);
  const faceletsRef = useRef(SOLVED);
  const commit = useCallback((f) => { faceletsRef.current = f; setFacelets(f); }, []);

  const cubeRef = useRef(null);
  const clientRef = useRef(null);

  const [engine, setEngine] = useState({ status: 'loading', text: '' }); // loading | ready | error
  const [engineGen, setEngineGen] = useState(0);
  const [validation, setValidation] = useState({ status: 'pending' }); // pending | ok | bad
  const [tab, setTab] = useState('net');
  const [brush, setBrush] = useState('U');
  const [draft, setDraft] = useState(null); // facelet text box while it is being edited
  const [scrambleText, setScrambleText] = useState('');
  const [budget, setBudget] = useState(250);
  const [speed, setSpeed] = useState(1);
  const speedRef = useRef(1);
  const [solving, setSolving] = useState(false);
  const [notice, setNotice] = useState(null); // {kind:'error'|'info', text}
  const [copied, setCopied] = useState(false);

  // ---- solution playback -----------------------------------------------------------------------
  const [solution, setSolution] = useState(null); // {moves, states[0..n], stats}
  const solRef = useRef(null);
  const [index, setIndex] = useState(0); // number of solution moves currently applied
  const idxRef = useRef(0);
  const [playing, setPlaying] = useState(false);
  const tokenRef = useRef(0);

  useEffect(() => { speedRef.current = speed; }, [speed]);

  const stopPlayback = useCallback(() => {
    tokenRef.current++;
    setPlaying(false);
    cubeRef.current?.finish();
  }, []);

  const applyIndex = useCallback((i) => {
    idxRef.current = i;
    setIndex(i);
    commit(solRef.current.states[i]);
  }, [commit]);

  const clearSolution = useCallback(() => {
    stopPlayback();
    solRef.current = null;
    idxRef.current = 0;
    setSolution(null);
    setIndex(0);
  }, [stopPlayback]);

  const jumpTo = useCallback((i) => {
    const s = solRef.current;
    if (!s) return;
    stopPlayback();
    applyIndex(Math.max(0, Math.min(s.moves.length, i)));
  }, [stopPlayback, applyIndex]);

  /** Animated single step; dir = +1 (forward) or -1 (back). */
  const animStep = useCallback(async (dir) => {
    const s = solRef.current;
    if (!s) return false;
    const i = idxRef.current;
    const j = i + dir;
    if (j < 0 || j > s.moves.length) return false;
    const move = dir > 0 ? s.moves[i] : invertMove(s.moves[j]);
    applyIndex(j);
    await cubeRef.current?.animateMove(move, BASE_MOVE_MS / speedRef.current, s.states[j]);
    return true;
  }, [applyIndex]);

  const step = useCallback(async (dir) => {
    stopPlayback();
    await animStep(dir);
  }, [stopPlayback, animStep]);

  const play = useCallback(async () => {
    const s = solRef.current;
    if (!s) return;
    stopPlayback();
    if (idxRef.current >= s.moves.length) applyIndex(0);
    const tok = ++tokenRef.current;
    setPlaying(true);
    while (tok === tokenRef.current && idxRef.current < s.moves.length) {
      await animStep(1);
    }
    if (tok === tokenRef.current) setPlaying(false);
  }, [stopPlayback, applyIndex, animStep]);

  // ---- engine (classic Web Worker) lifecycle -----------------------------------------------------
  useEffect(() => {
    setEngine({ status: 'loading', text: '' });
    const client = new SolverClient('/solver.worker.js');
    clientRef.current = client;
    client.ready
      .then(({ initMs }) => {
        if (clientRef.current === client) setEngine({ status: 'ready', text: `${Number(initMs).toFixed(0)}ms` });
      })
      .catch((err) => {
        if (clientRef.current === client) setEngine({ status: 'error', text: err.message });
      });
    return () => { client.terminate(); if (clientRef.current === client) clientRef.current = null; };
  }, [engineGen]);

  // ---- live validation (local checks first, then the engine's exact verdict) ---------------------
  useEffect(() => {
    if (solution) { setValidation({ status: 'ok' }); return undefined; }
    const local = basicFaceletCheck(facelets);
    if (local) { setValidation({ status: 'bad', error: local }); return undefined; }
    if (engine.status !== 'ready') { setValidation({ status: 'pending' }); return undefined; }
    setValidation({ status: 'pending' });
    let stale = false;
    const t = setTimeout(() => {
      clientRef.current?.validate(facelets)
        .then((r) => { if (!stale) setValidation(r.ok ? { status: 'ok' } : { status: 'bad', error: r.error }); })
        .catch((err) => { if (!stale) setEngine({ status: 'error', text: err.message }); });
    }, 120);
    return () => { stale = true; clearTimeout(t); };
  }, [facelets, engine.status, solution]);

  // ---- editing the cube ---------------------------------------------------------------------------
  const editCube = useCallback((f) => {
    clearSolution();
    setNotice(null);
    commit(f);
  }, [clearSolution, commit]);

  const onPaint = useCallback((idx) => {
    const f = faceletsRef.current;
    if (f[idx] === brush) return;
    editCube(f.slice(0, idx) + brush + f.slice(idx + 1));
  }, [brush, editCube]);

  const onFaceletInput = (e) => {
    const v = e.target.value.toUpperCase().replace(/\s+/g, '');
    setDraft(v);
    if (/^[URFDLB]{54}$/.test(v) && v !== faceletsRef.current) editCube(v);
  };

  const onReset = () => { setDraft(null); setScrambleText(''); editCube(SOLVED); };

  const applyScramble = (text) => {
    try {
      const moves = parseMoves(text);
      setDraft(null);
      editCube(applyMoves(SOLVED, moves));
    } catch (err) {
      setNotice({ kind: 'error', text: `${err.message}. Use Singmaster notation, e.g. R U R' U2 F.` });
    }
  };

  const onRandomize = () => {
    const text = randomScramble(25).join(' ');
    setScrambleText(text);
    applyScramble(text);
  };

  // ---- solving (always inside the worker) ---------------------------------------------------------
  const onSolve = async () => {
    const client = clientRef.current;
    const f = faceletsRef.current;
    setNotice(null);
    const local = basicFaceletCheck(f);
    if (local) return setNotice({ kind: 'error', text: `Invalid: ${local}` });
    if (isSolved(f)) return setNotice({ kind: 'info', text: 'The cube is already solved.' });
    if (!client || engine.status !== 'ready') return setNotice({ kind: 'error', text: `Engine is not ready: ${engine.text || 'still loading'}` });
    clearSolution();
    setSolving(true);
    try {
      const v = await client.validate(f);
      if (!v.ok) return setNotice({ kind: 'error', text: `Invalid: ${v.error}` });
      const r = await client.solve(f, budget);
      if (!r.ok) return setNotice({ kind: 'error', text: `Solve failed: ${r.error || 'unknown engine error'}` });
      const moves = parseMoves(r.solution);
      const states = [f];
      for (const m of moves) states.push(applyMoves(states[states.length - 1], [m]));
      if (!isSolved(states[states.length - 1])) {
        return setNotice({ kind: 'error', text: `Internal error: solution "${r.solution}" does not solve this cube.` });
      }
      const sol = { moves, states, stats: r };
      solRef.current = sol;
      idxRef.current = 0;
      setSolution(sol);
      setIndex(0);
      play();
    } catch (err) {
      setEngine({ status: 'error', text: err.message });
      setNotice({ kind: 'error', text: `Engine failure: ${err.message}` });
    } finally {
      setSolving(false);
    }
  };

  // ---- derived UI state ---------------------------------------------------------------------------
  const counts = useMemo(() => {
    const c = {};
    for (const ch of facelets) c[ch] = (c[ch] || 0) + 1;
    return c;
  }, [facelets]);

  const canSolve = engine.status === 'ready' && validation.status === 'ok' && !solving;
  const nMoves = solution ? solution.moves.length : 0;
  const stats = solution?.stats;
  const faceletText = draft ?? facelets;
  const faceletTextBad = draft !== null && !/^[URFDLB]{54}$/.test(draft);

  const activeChip = useRef(null);
  useEffect(() => { activeChip.current?.scrollIntoView({ block: 'nearest', inline: 'center', behavior: 'smooth' }); }, [index, solution]);

  const copyFacelets = async () => {
    try { await navigator.clipboard.writeText(facelets); setCopied(true); setTimeout(() => setCopied(false), 1200); }
    catch { setNotice({ kind: 'error', text: 'Clipboard is not available in this browser context.' }); }
  };

  const onViewerError = useCallback((text) => setNotice({ kind: 'error', text }), []);

  return (
    <div className="flex min-h-full flex-col lg:h-full">
      {/* ---------------------------------------------------------------- header */}
      <header className="flex flex-wrap items-center gap-x-4 gap-y-2 border-b border-slate-800 bg-slate-950/80 px-4 py-2.5">
        <h1 className="text-lg font-semibold tracking-tight text-white">CubeEngine</h1>
        <div className="flex flex-wrap gap-1.5">
          {['C++20', 'WebAssembly', 'Kociemba Two-Phase'].map((t) => (
            <span key={t} className="rounded-full border border-slate-700 bg-slate-900 px-2.5 py-0.5 text-[11px] text-slate-300">{t}</span>
          ))}
        </div>
        <div className="ml-auto flex items-center gap-4">
          <div className="flex items-center gap-2 text-xs text-slate-400" role="status">
            <span className={`h-2 w-2 rounded-full ${engine.status === 'ready' ? 'bg-emerald-400' : engine.status === 'error' ? 'bg-red-500' : 'animate-pulse bg-amber-400'}`} />
            {engine.status === 'loading' && 'Loading engine...'}
            {engine.status === 'ready' && `Engine ready · ${engine.text}`}
            {engine.status === 'error' && (
              <>
                <span className="max-w-[28ch] truncate text-red-300" title={engine.text}>Engine error: {engine.text}</span>
                <button className="rounded border border-slate-700 px-2 py-0.5 text-slate-200 hover:bg-slate-800" onClick={() => setEngineGen((g) => g + 1)}>Retry</button>
              </>
            )}
          </div>
          <a href={GITHUB_URL} target="_blank" rel="noreferrer" className="flex items-center gap-1.5 text-xs text-slate-400 hover:text-white">
            <GithubMark /> GitHub
          </a>
        </div>
      </header>

      {/* ---------------------------------------------------------------- main */}
      <main className="grid min-h-0 flex-1 gap-3 p-3 lg:grid-cols-[3fr_2fr]">
        {/* left: 3D viewer */}
        <section className="relative h-[52vh] min-h-[320px] overflow-hidden rounded-xl border border-slate-800 bg-[radial-gradient(ellipse_at_50%_40%,#171c2b_0%,#0b0e17_65%,#07090f_100%)] lg:h-auto">
          <CubeViewer ref={cubeRef} facelets={facelets} onError={onViewerError} />
          <button
            onClick={() => cubeRef.current?.resetView()}
            className="absolute right-3 top-3 inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-slate-900/80 px-2.5 py-1.5 text-xs text-slate-200 backdrop-blur hover:bg-slate-800"
          >
            <Camera size={14} /> Reset View
          </button>
          <div className="pointer-events-none absolute bottom-2 left-3 text-[11px] text-slate-500">Drag to orbit · scroll to zoom</div>
        </section>

        {/* right: editor + controls */}
        <section className="flex min-h-0 flex-col gap-3 overflow-y-auto pr-0.5">
          <div className={`${card} p-3`}>
            <div className="mb-3 flex gap-1 rounded-lg bg-slate-950/70 p-1" role="tablist">
              {[['net', '2D Net'], ['string', 'Facelet String']].map(([k, label]) => (
                <button key={k} role="tab" aria-selected={tab === k} onClick={() => setTab(k)}
                  className={`flex-1 rounded-md px-3 py-1.5 text-sm transition ${tab === k ? 'bg-slate-700 text-white' : 'text-slate-400 hover:text-slate-200'}`}>
                  {label}
                </button>
              ))}
            </div>

            {tab === 'net' ? (
              <div className="space-y-3">
                <div className="flex flex-wrap gap-1.5" role="radiogroup" aria-label="Paint colour">
                  {FACE_CHARS.split('').map((c) => {
                    const off = (counts[c] || 0) !== 9;
                    return (
                      <button key={c} role="radio" aria-checked={brush === c} onClick={() => setBrush(c)}
                        className={`flex items-center gap-1.5 rounded-lg border px-2 py-1 text-xs transition ${brush === c ? 'border-slate-200 bg-slate-800' : 'border-slate-700 hover:bg-slate-800/60'}`}>
                        <span className="h-4 w-4 rounded" style={{ background: COLORS[c] }} />
                        <span className="text-slate-300">{COLOR_NAMES[c]}</span>
                        <span className={`font-mono ${off ? 'rounded bg-red-500/15 px-1 text-red-300' : 'text-slate-500'}`}>{counts[c] || 0}/9</span>
                      </button>
                    );
                  })}
                </div>
                <NetPainter facelets={facelets} brush={brush} onPaint={onPaint} disabled={playing || solving} />
              </div>
            ) : (
              <div className="space-y-2">
                <label className="text-xs text-slate-400" htmlFor="facelets">54-character URFDLB string</label>
                <textarea
                  id="facelets" rows={3} spellCheck={false} value={faceletText}
                  onChange={onFaceletInput} onBlur={() => setDraft(null)} disabled={playing || solving}
                  className={`w-full resize-none rounded-lg border bg-slate-950 p-2 font-mono text-[13px] tracking-wider outline-none focus:border-slate-500 ${faceletTextBad ? 'border-red-700' : 'border-slate-700'}`}
                />
                <div className="flex items-center gap-2 text-xs text-slate-500">
                  <span className={faceletTextBad ? 'text-red-300' : ''}>{faceletText.length}/54</span>
                  {faceletTextBad && <span className="text-red-300">only U R F D L B are accepted; nothing is applied until it is a full 54 characters</span>}
                  <button onClick={copyFacelets} className="ml-auto inline-flex items-center gap-1 rounded border border-slate-700 px-2 py-1 text-slate-300 hover:bg-slate-800">
                    {copied ? <Check size={12} /> : null} {copied ? 'Copied' : 'Copy'}
                  </button>
                  <button onClick={onReset} className="inline-flex items-center gap-1 rounded border border-slate-700 px-2 py-1 text-slate-300 hover:bg-slate-800">
                    <RotateCcw size={12} /> Reset Solved
                  </button>
                </div>
              </div>
            )}

            {/* live validation */}
            <div
              role="status"
              className={`mt-3 flex items-start gap-2 rounded-lg border px-3 py-2 text-sm ${
                validation.status === 'ok' ? 'border-emerald-800/70 bg-emerald-950/40 text-emerald-300'
                  : validation.status === 'bad' ? 'border-red-800/70 bg-red-950/40 text-red-300'
                    : 'border-slate-800 bg-slate-950/40 text-slate-400'}`}
            >
              {validation.status === 'ok' && <><CheckCircle2 size={16} className="mt-0.5 shrink-0" /> Valid solvable state</>}
              {validation.status === 'bad' && <><AlertTriangle size={16} className="mt-0.5 shrink-0" /> <span>Invalid: {validation.error}</span></>}
              {validation.status === 'pending' && <><Loader2 size={16} className="mt-0.5 shrink-0 animate-spin" /> Waiting for engine to validate...</>}
            </div>
          </div>

          {/* controls */}
          <div className={`${card} space-y-3 p-3`}>
            <form className="flex gap-2" onSubmit={(e) => { e.preventDefault(); if (scrambleText.trim()) applyScramble(scrambleText); }}>
              <input
                value={scrambleText} onChange={(e) => setScrambleText(e.target.value)}
                placeholder="Scramble, e.g. R U R' U' F2 ... (Enter to apply)" aria-label="Scramble"
                disabled={playing || solving}
                className="min-w-0 flex-1 rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm outline-none focus:border-slate-500"
              />
              <button type="button" onClick={onRandomize} disabled={playing || solving}
                className="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-slate-800/70 px-3 text-sm hover:bg-slate-700 disabled:opacity-40">
                <Shuffle size={15} /> Randomize
              </button>
            </form>

            <div className="flex flex-wrap items-center gap-3">
              <div className="flex items-center gap-2 text-xs text-slate-400">
                Time budget
                <div className="flex overflow-hidden rounded-lg border border-slate-700" role="radiogroup" aria-label="Time budget">
                  {BUDGETS.map((b) => (
                    <button key={b} role="radio" aria-checked={budget === b} onClick={() => setBudget(b)}
                      className={`px-2.5 py-1.5 font-mono text-xs ${budget === b ? 'bg-slate-600 text-white' : 'bg-slate-900 text-slate-400 hover:bg-slate-800'}`}>
                      {b}ms
                    </button>
                  ))}
                </div>
              </div>
              <button onClick={onSolve} disabled={!canSolve}
                className="ml-auto inline-flex items-center gap-2 rounded-lg bg-emerald-600 px-5 py-2 text-sm font-semibold text-white shadow-lg shadow-emerald-900/30 transition hover:bg-emerald-500 disabled:cursor-not-allowed disabled:opacity-40">
                {solving ? <Loader2 size={16} className="animate-spin" /> : <Zap size={16} />}
                {solving ? 'Solving...' : 'Solve Cube'}
              </button>
            </div>

            {notice && (
              <div role="alert" className={`flex items-start gap-2 rounded-lg border px-3 py-2 text-sm ${notice.kind === 'error' ? 'border-red-800/70 bg-red-950/40 text-red-300' : 'border-sky-800/70 bg-sky-950/40 text-sky-300'}`}>
                <AlertTriangle size={16} className="mt-0.5 shrink-0" /> {notice.text}
              </div>
            )}
          </div>
        </section>
      </main>

      {/* ---------------------------------------------------------------- bottom bar */}
      <footer className="space-y-2 border-t border-slate-800 bg-slate-950/80 px-3 py-2">
        <div className="flex divide-x divide-slate-800 overflow-hidden rounded-lg border border-slate-800 bg-slate-900/50">
          <Stat label="Moves" value={stats ? stats.moveCount : '—'} />
          <Stat label="Solve time" value={stats ? Number(stats.solveMs).toFixed(1) : '—'} sub={stats ? 'ms' : ''} />
          <Stat label="Phase 1 / 2" value={stats ? `${stats.phase1Moves} / ${stats.phase2Moves}` : '—'} />
          <Stat label="Nodes" value={stats ? Number(stats.nodesSearched).toLocaleString() : '—'} />
        </div>

        <div className="flex h-10 items-center gap-1.5 overflow-x-auto rounded-lg border border-slate-800 bg-slate-900/40 px-2" aria-label="Solution moves">
          {solution ? solution.moves.map((m, i) => {
            const active = index === i + 1;
            return (
              <button key={i} ref={active ? activeChip : null} onClick={() => jumpTo(i + 1)}
                className={`shrink-0 rounded-md px-2.5 py-1 font-mono text-sm transition ${active ? 'bg-emerald-600 text-white' : i < index ? 'bg-slate-800 text-slate-500 hover:text-slate-300' : 'bg-slate-800/60 text-slate-200 hover:bg-slate-700'}`}>
                {m}
              </button>
            );
          }) : <span className="px-1 text-xs text-slate-500">Solve the cube to see clickable solution moves here.</span>}
        </div>

        <div className="flex flex-wrap items-center justify-center gap-2">
          <button className={iconBtn} disabled={!solution || index === 0} onClick={() => jumpTo(0)} aria-label="Jump to start"><SkipBack size={16} /></button>
          <button className={iconBtn} disabled={!solution || index === 0} onClick={() => step(-1)} aria-label="Step back"><ChevronLeft size={18} /></button>
          <button className={`${iconBtn} w-12 !bg-emerald-600 !border-emerald-500 hover:!bg-emerald-500`} disabled={!solution}
            onClick={() => (playing ? stopPlayback() : play())} aria-label={playing ? 'Pause' : 'Play'}>
            {playing ? <Pause size={18} /> : <Play size={18} />}
          </button>
          <button className={iconBtn} disabled={!solution || index === nMoves} onClick={() => step(1)} aria-label="Step forward"><ChevronRight size={18} /></button>
          <button className={iconBtn} disabled={!solution || index === nMoves} onClick={() => jumpTo(nMoves)} aria-label="Jump to end"><SkipForward size={16} /></button>
          <label className="ml-3 flex items-center gap-2 text-xs text-slate-400">
            Speed
            <input type="range" min="0.5" max="3" step="0.25" value={speed} onChange={(e) => setSpeed(Number(e.target.value))} className="w-32 accent-emerald-500" />
            <span className="w-9 font-mono text-slate-300">{speed.toFixed(2).replace(/0$/, '')}x</span>
          </label>
          <span className="ml-3 font-mono text-xs text-slate-500">{solution ? `${index}/${nMoves}` : ''}</span>
        </div>
      </footer>
    </div>
  );
}
