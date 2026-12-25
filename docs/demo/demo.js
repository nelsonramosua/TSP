"use strict";

const SIZE = 1000;       // the map is SIZE x SIZE units
const MARGIN = 30;       // kept free around generated cities
const PLAY_MS = 6000;    // longest playback, however many steps there are
const STEP_MS = 90;      // slowest pace per step

// Latitude and longitude of the 18 district capitals of mainland Portugal
const DISTRICT_CAPITALS = [
  [40.64, -8.65], [38.02, -7.86], [41.55, -8.43], [41.81, -6.76], [39.82, -7.49], [40.21, -8.43],
  [38.57, -7.91], [37.02, -7.93], [40.54, -7.27], [39.74, -8.81], [38.72, -9.14], [39.29, -7.43],
  [41.15, -8.61], [39.24, -8.69], [38.52, -8.89], [41.69, -8.83], [41.30, -7.74], [40.66, -7.91],
];

const $ = (id) => document.getElementById(id);
const canvas = $("map");
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");

let cities = [];
let results = [];        // { algorithm, frames, ms }, for the current cities
let shown = null;        // the result on the map
let playing = 0;         // requestAnimationFrame handle
let algorithms = [];
let maxCities = 200;
let worker = null;
let running = null;      // the algorithm being run

// ---------------------------------------------------------------- drawing

function draw() {
  const ratio = devicePixelRatio || 1;
  const box = canvas.getBoundingClientRect();
  canvas.width = Math.round(box.width * ratio);
  canvas.height = Math.round(box.height * ratio);
  const { scale, left, top } = view();
  const ctx = canvas.getContext("2d");
  const style = getComputedStyle(document.documentElement);
  ctx.setTransform(scale * ratio, 0, 0, scale * ratio, left * ratio, top * ratio);

  const frame = shown?.frames[$("frame").valueAsNumber];
  if (frame) {
    ctx.beginPath();
    for (const c of frame.path) ctx.lineTo(...cities[c]);
    if (frame.path.length === cities.length) ctx.closePath();
    ctx.strokeStyle = style.getPropertyValue("--tour");
    ctx.lineWidth = 2.5 / scale;
    ctx.lineJoin = "round";
    ctx.stroke();
  }
  ctx.fillStyle = style.getPropertyValue("--city");
  for (const [x, y] of cities) {
    ctx.beginPath();
    ctx.arc(x, y, 4.5 / scale, 0, 2 * Math.PI);
    ctx.fill();
  }
}

// the square map is centred in the canvas, whatever its shape (in CSS pixels)
function view() {
  const { width, height } = canvas.getBoundingClientRect();
  const scale = Math.min(width, height) / SIZE;
  return { scale, left: (width - scale * SIZE) / 2, top: (height - scale * SIZE) / 2 };
}

function showFrame(index) {
  $("frame").value = index;
  const frame = shown.frames[index];
  const partial = frame.path.length < cities.length ? `, ${frame.path.length} of ${cities.length} cities` : "";
  $("readout").textContent = `${shown.algorithm.name}: length ${frame.cost.toFixed(1)}, step ${index + 1} of ${shown.frames.length}${partial}`;
  draw();
}

// ---------------------------------------------------------------- playback

function stop() {
  cancelAnimationFrame(playing);
  playing = 0;
  $("play").textContent = "Play";
}

function play() {
  stop();
  const last = shown.frames.length - 1;
  const first = $("frame").valueAsNumber >= last ? 0 : $("frame").valueAsNumber;
  if (last === 0) return showFrame(0);
  const pace = Math.min(STEP_MS, PLAY_MS / last);
  let start = null;
  const tick = (now) => {
    start ??= now;
    const index = Math.min(last, first + Math.floor((now - start) / pace));
    showFrame(index);
    if (index === last) stop();
    else playing = requestAnimationFrame(tick);
  };
  $("play").textContent = "Pause";
  playing = requestAnimationFrame(tick);
}

function show(result) {
  stop();
  shown = result;
  const steps = result.frames.length;
  $("frame").max = steps - 1;
  $("frame").disabled = $("play").disabled = steps < 2;
  if (reducedMotion.matches || steps < 2) showFrame(steps - 1);
  else { $("frame").value = 0; play(); }
  renderResults();
}

// ---------------------------------------------------------------- results

const finalCost = (result) => result.frames.at(-1).cost;

function renderResults() {
  $("no-results").hidden = results.length > 0;
  const best = Math.min(...results.map(finalCost));
  $("results").replaceChildren(...[...results].sort((a, b) => finalCost(a) - finalCost(b)).map((result) => {
    const row = document.createElement("tr");
    if (result === shown) row.setAttribute("aria-current", "true");
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = result.algorithm.name;
    button.onclick = () => show(result);
    const gap = 100 * (finalCost(result) / best - 1);
    const texts = [finalCost(result).toFixed(1), gap < 0.005 ? "best" : `+${gap.toFixed(2)}%`,
                   result.ms < 1000 ? `${result.ms.toFixed(1)} ms` : `${(result.ms / 1000).toFixed(1)} s`];
    row.insertCell().append(button);
    for (const text of texts) row.insertCell().textContent = text;
    return row;
  }));
}

// ---------------------------------------------------------------- cities and controls

function setCities(next) {
  if (running) cancel();
  stop();
  cities = next;
  results = [];
  shown = null;
  $("frame").max = $("frame").value = 0;
  $("frame").disabled = $("play").disabled = true;
  $("readout").textContent = "No tour yet";
  renderResults();
  refreshControls();
  draw();
}

function refreshControls() {
  $("city-count").textContent = `(${cities.length} of at most ${maxCities})`;
  const select = $("algorithm");
  for (const option of select.options) {
    const { name, limit } = algorithms[option.value];
    option.disabled = cities.length > limit;
    option.textContent = option.disabled ? `${name} (up to ${limit} cities)` : name;
  }
  const tooLarge = select.selectedOptions[0]?.disabled ?? true;
  $("run").disabled = running !== null || cities.length < 3 || tooLarge;
  $("cancel").hidden = running === null;
  select.disabled = running !== null || algorithms.length === 0;
  if (algorithms.length && !running) {
    setStatus(cities.length < 3 ? "Add at least 3 cities." : tooLarge ? "Too many cities for this algorithm." : "");
  }
}

function setStatus(text, isError = false) {
  $("status").textContent = text;
  $("status").classList.toggle("error", isError);
}

function randomCities(count) {
  const coordinate = () => MARGIN + Math.random() * (SIZE - 2 * MARGIN);
  return Array.from({ length: count }, () => [coordinate(), coordinate()]);
}

function districtCapitals() {
  // equirectangular projection around the middle of the country, fitted to the map's height
  const shrink = Math.cos((39.5 * Math.PI) / 180);
  const points = DISTRICT_CAPITALS.map(([lat, lon]) => [lon * shrink, -lat]);
  const [xs, ys] = [0, 1].map((axis) => points.map((p) => p[axis]));
  const [minX, maxX, minY, maxY] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
  const scale = (SIZE - 2 * MARGIN) / (maxY - minY);
  return points.map(([x, y]) => [SIZE / 2 + (x - (minX + maxX) / 2) * scale, MARGIN + (y - minY) * scale]);
}

canvas.addEventListener("click", (event) => {
  const box = canvas.getBoundingClientRect();
  const { scale, left, top } = view();
  const x = (event.clientX - box.left - left) / scale, y = (event.clientY - box.top - top) / scale;
  if (x < 0 || y < 0 || x > SIZE || y > SIZE) return;
  const hit = cities.findIndex(([cx, cy]) => Math.hypot(cx - x, cy - y) * scale < 10);
  if (hit >= 0) setCities(cities.filter((_, i) => i !== hit));
  else if (cities.length < maxCities) setCities([...cities, [x, y]]);
  else setStatus(`The demo takes at most ${maxCities} cities.`, true);
});

$("random").onclick = () => {
  const input = $("random-n");
  const count = Math.min(maxCities, Math.max(3, Math.round(input.valueAsNumber) || 40));
  input.value = count;
  setCities(randomCities(count));
};
$("portugal").onclick = () => setCities(districtCapitals());
$("clear").onclick = () => setCities([]);
$("algorithm").onchange = refreshControls;
$("play").onclick = () => (playing ? stop() : play());
$("frame").oninput = () => { stop(); showFrame($("frame").valueAsNumber); };
new ResizeObserver(draw).observe(canvas);
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", draw);

// ---------------------------------------------------------------- solver

function startWorker() {
  worker = new Worker("worker.js");
  worker.onerror = () => finish("The solver could not be started.");
  worker.onmessage = ({ data }) => {
    if (data.type === "ready") {
      if (algorithms.length) return; // restarted after a cancel
      ({ algorithms, maxCities } = data);
      const groups = [["Exact", (a) => a.exact], ["Heuristic", (a) => !a.exact]];
      for (const [label, belongs] of groups) {
        const group = document.createElement("optgroup");
        group.label = label;
        group.append(...algorithms.filter(belongs).map((a) => new Option(a.name, a.index)));
        $("algorithm").append(group);
      }
      $("algorithm").value = algorithms.find((a) => a.id === "2opt").index;
      refreshControls();
    } else if (data.type === "solved") {
      const result = { algorithm: running, frames: data.frames, ms: data.ms };
      results = [...results.filter((r) => r.algorithm !== running), result];
      finish();
      show(result);
    } else finish(data.message);
  };
}

function finish(error) {
  running = null;
  refreshControls();
  if (error) setStatus(error, true);
}

function cancel() {
  worker.terminate();
  startWorker();
  finish();
}

$("run").onclick = () => {
  running = algorithms[$("algorithm").value];
  refreshControls();
  setStatus(`Running ${running.name}…`);
  worker.postMessage({ algorithm: running.index, cities, seed: Math.floor(Math.random() * 2 ** 31) });
};
$("cancel").onclick = cancel;

setCities(randomCities(40));
startWorker();