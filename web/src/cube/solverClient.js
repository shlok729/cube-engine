// Talks to the classic Web Worker (public/solver.worker.js). solve_cube never runs on the main thread.

const INIT_TIMEOUT_MS = 30000;

export class SolverClient {
  constructor(url = '/solver.worker.js') {
    this.pending = new Map();
    this.nextId = 1;
    this.dead = null; // Error once the worker has failed fatally
    this.worker = null;

    this.ready = new Promise((resolve, reject) => {
      this._resolveReady = resolve;
      this._rejectReady = reject;
    });
    this.ready.catch(() => {}); // avoid unhandled-rejection noise; callers still see it via await

    try {
      this.worker = new Worker(url); // classic worker (importScripts inside)
    } catch (err) {
      this._fail(new Error('Could not start solver worker: ' + (err?.message ?? err)));
      return;
    }
    this._initTimer = setTimeout(
      () => this._fail(new Error('Solver worker did not initialise within 30 s.')), INIT_TIMEOUT_MS);

    this.worker.onmessage = (e) => this._onMessage(e.data || {});
    this.worker.onerror = (e) => {
      e.preventDefault?.();
      this._fail(new Error('Solver worker crashed: ' + (e.message || 'failed to load /solver.worker.js or the WASM module')));
    };
    this.worker.onmessageerror = () => this._fail(new Error('Solver worker sent an unreadable message.'));
  }

  _onMessage(msg) {
    if (msg.type === 'ready') {
      clearTimeout(this._initTimer);
      this._resolveReady({ initMs: msg.initMs });
    } else if (msg.type === 'error') {
      this._fail(new Error(msg.error || 'Unknown solver worker error.'));
    } else if (msg.type === 'result') {
      const p = this.pending.get(msg.id);
      if (!p) return;
      this.pending.delete(msg.id);
      clearTimeout(p.timer);
      p.resolve(msg.data);
    }
  }

  _fail(err) {
    if (this.dead) return;
    this.dead = err;
    clearTimeout(this._initTimer);
    this._rejectReady(err);
    for (const [, p] of this.pending) { clearTimeout(p.timer); p.reject(err); }
    this.pending.clear();
    this.worker?.terminate();
  }

  _request(type, payload, timeoutMs) {
    if (this.dead) return Promise.reject(this.dead);
    return this.ready.then(() => new Promise((resolve, reject) => {
      if (this.dead) return reject(this.dead);
      const id = this.nextId++;
      const timer = setTimeout(() => {
        this.pending.delete(id);
        // A hung search cannot be cancelled inside WASM; kill the worker so the UI can restart it.
        this._fail(new Error(`Solver did not answer within ${Math.round(timeoutMs / 1000)} s and was stopped.`));
      }, timeoutMs);
      this.pending.set(id, { resolve, reject, timer });
      this.worker.postMessage({ id, type, ...payload });
    }));
  }

  /** -> {ok:true} | {ok:false,error}; rejects only if the worker itself is broken. */
  validate(facelets) { return this._request('validate', { facelets }, 10000); }

  /** -> {ok:true,solution,moveCount,...} | {ok:false,error} */
  solve(facelets, budgetMs = 200) { return this._request('solve', { facelets, budgetMs }, budgetMs + 60000); }

  terminate() {
    this._fail(new Error('Solver worker terminated.'));
  }
}
