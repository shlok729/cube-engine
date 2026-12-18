// Classic Web Worker: loads the Emscripten module and serves validate/solve requests.
importScripts('/wasm/cube_engine.js');

let mod = null;

function call(name, argTypes, args) {
  return JSON.parse(mod.ccall(name, 'string', argTypes, args));
}

const ready = createCubeEngine({ locateFile: (path) => '/wasm/' + path })
  .then((m) => {
    mod = m;
    const init = call('init_tables', [], []);
    self.postMessage({ type: 'ready', initMs: init.initMs });
  })
  .catch((err) => {
    self.postMessage({ type: 'error', error: 'WASM init failed: ' + (err && err.message ? err.message : String(err)) });
  });

self.onmessage = async (e) => {
  const { id, type, facelets, budgetMs } = e.data || {};
  try {
    await ready;
    if (!mod) throw new Error('Solver engine is not initialised.');
    let data;
    if (type === 'validate') data = call('validate_cube', ['string'], [String(facelets)]);
    else if (type === 'solve') data = call('solve_cube', ['string', 'number'], [String(facelets), budgetMs | 0]);
    else throw new Error('Unknown message type: ' + type);
    self.postMessage({ id, type: 'result', data });
  } catch (err) {
    self.postMessage({ id, type: 'result', data: { ok: false, error: err && err.message ? err.message : String(err) } });
  }
};
