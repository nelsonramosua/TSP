// Runs the C solvers (tsp.wasm) off the main thread, so the page stays responsive and a run can be cancelled by terminating the worker.
"use strict";

let wasm; // the module's exports

// tsp.wasm is a WASI module, but all it does with the outside world is print progress and read the clock.
// Discard the first, provide the second, and refuse everything else.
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
    clock_time_get(id, precision, out) {
      new DataView(wasm.memory.buffer).setBigUint64(out, BigInt(Math.round(performance.now() * 1e6)), true);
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
    directed: !!wasm.demo_algorithm_digraphs(i),
  }));
  postMessage({ type: "ready", algorithms, maxCities: wasm.demo_max_cities() });
})();
ready.catch((error) => postMessage({ type: "error", message: `Could not load the solver: ${error.message}` }));

// problem: { n, distances (n*n, from row to column), directed, seed } for a tour; for vehicle routing also { capacity, demands }, and perhaps { windows: { ready, due, service } }.
// The depot is the first city.
onmessage = async ({ data: { algorithm, problem } }) => {
  try {
    await ready;
  } catch { return; } // already reported
  try {
    const { n, distances, directed, seed, capacity, demands, windows } = problem;
    const write = (pointer, values, Type = Float64Array) => new Type(wasm.memory.buffer, pointer, values.length).set(values);
    write(wasm.demo_distances(), distances);
    if (demands) write(wasm.demo_demands(), demands, Uint32Array);
    if (windows) for (const name of ["ready", "due", "service"]) write(wasm[`demo_${name}`](), windows[name]);

    const start = performance.now();
    const count = demands ? wasm.demo_solve_routes(algorithm, n, capacity, windows ? 1 : 0, seed) : wasm.demo_solve(algorithm, n, directed ? 1 : 0, seed);
    const ms = performance.now() - start;
    if (!count) throw new Error("No solution found.");

    const frames = Array.from({ length: count }, (_, f) => ({
      cost: wasm.demo_frame_cost(f),
      path: new Uint32Array(wasm.memory.buffer, wasm.demo_frame_path(f), wasm.demo_frame_count(f)).slice(),
    }));
    postMessage({ type: "solved", frames, ms });
  } catch (error) {
    postMessage({ type: "error", message: error.message });
  }
};
