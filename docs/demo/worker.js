// Runs the C solvers (tsp.wasm) off the main thread, so the page stays responsive and a run can be cancelled by terminating the worker.
"use strict";

let wasm; // the module's exports

// tsp.wasm is a WASI module, but all it does with the outside world is print progress. 
// Discard that, and refuse everything else.
function wasiStubs(module) {
  const ERRNO_BADF = 8;
  const env = {};
  for (const { module: ns, name } of WebAssembly.Module.imports(module)) (env[ns] ??= {})[name] = () => ERRNO_BADF;
  Object.assign(env.wasi_snapshot_preview1 ??= {}, {
    fd_write(fd, iovs, iovsLen, written) {
      const view = new DataView(wasm.memory.buffer);
      let total = 0;
      for (let i = 0; i < iovsLen; i++) total += view.getUint32(iovs + 8 * i + 4, true);
      view.setUint32(written, total, true);
      return 0;
    },
    proc_exit(code) { throw new Error(`solver aborted (${code})`); },
  });
  return env;
}

function readString(pointer) {
  const bytes = new Uint8Array(wasm.memory.buffer, pointer);
  return new TextDecoder().decode(bytes.slice(0, bytes.indexOf(0)));
}

const ready = (async () => {
  const response = await fetch("tsp.wasm");
  if (!response.ok) throw new Error(`tsp.wasm: HTTP ${response.status}`);
  const module = await WebAssembly.compile(await response.arrayBuffer());
  wasm = (await WebAssembly.instantiate(module, wasiStubs(module))).exports;
  wasm._initialize?.();

  const algorithms = Array.from({ length: wasm.demo_num_algorithms() }, (_, i) => ({
    index: i,
    id: readString(wasm.demo_algorithm_id(i)),
    name: readString(wasm.demo_algorithm_name(i)),
    limit: wasm.demo_algorithm_limit(i) || wasm.demo_max_cities(),
    exact: !!wasm.demo_algorithm_exact(i),
  }));
  postMessage({ type: "ready", algorithms, maxCities: wasm.demo_max_cities() });
})();
ready.catch((error) => postMessage({ type: "error", message: `Could not load the solver: ${error.message}` }));

onmessage = async ({ data: { algorithm, cities, seed } }) => {
  try {
    await ready;
  } catch { return; } // already reported
  try {
    new Float64Array(wasm.memory.buffer, wasm.demo_coords(), 2 * cities.length).set(cities.flat());
    const start = performance.now();
    const count = wasm.demo_solve(algorithm, cities.length, seed);
    const ms = performance.now() - start;
    if (!count) throw new Error("no tour found");

    const frames = Array.from({ length: count }, (_, f) => ({
      cost: wasm.demo_frame_cost(f),
      path: new Uint32Array(wasm.memory.buffer, wasm.demo_frame_path(f), wasm.demo_frame_count(f)).slice(),
    }));
    postMessage({ type: "solved", frames, ms });
  } catch (error) {
    postMessage({ type: "error", message: error.message });
  }
};