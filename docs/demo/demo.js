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
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");

// The vehicle routing methods. (The TSP ones come from the solver.)
const ROUTING = [
  { index: 0, id: "savings", name: "Clarke-Wright Savings" },
  { index: 1, id: "ruin-recreate", name: "Ruin & Recreate" },
];

let cities = [];         // [x, y]
let demands = [];        // one per city; the first city is the depot in vehicle routing, and its demand is ignored
let results = [];        // { algorithm, frames, ms }, for the current cities and problem
let shown = [];          // the results on the maps: none, one, or two in a race
let playing = 0;         // requestAnimationFrame handle
let tspAlgorithms = [];
let maxCities = 200;
let worker = null;
let race = null;         // while solving: { waiting: algorithms still to run, problem, done: results }

const isRouting = () => document.querySelector("[name=problem]:checked").value === "cvrp";
const algorithms = () => (isRouting() ? ROUTING : tspAlgorithms);
const byIndex = (index) => algorithms().find((a) => a.index === Number(index));

// ---------------------------------------------------------------- drawing

const maps = [
  { canvas: $("map"), caption: $("caption") },
  { canvas: $("map2"), caption: $("caption2") },
];

// Steps of the timeline are those of the longer run; the other one advances in proportion.
const timelineSteps = () => Math.max(0, ...shown.map((r) => r.frames.length));
function frameOf(result) {
  const last = timelineSteps() - 1;
  return last > 0 ? Math.round(($("frame").valueAsNumber / last) * (result.frames.length - 1)) : 0;
}

// a route's customers, without the depot
function routesIn(path) {
  const routes = [];
  let route = [];
  for (const c of path.slice(1)) {
    if (c === 0) { routes.push(route); route = []; } else route.push(c);
  }
  return routes;
}

function drawLine(ctx, points, close = false) {
  ctx.beginPath();
  for (const c of points) ctx.lineTo(...cities[c]);
  if (close) ctx.closePath();
  ctx.stroke();
}

// Colours follow the angle at which a route leaves the depot, so that they stay put as routes change, and neighbours differ:
// around the depot, successive routes are most of a half turn of hue apart.
function drawRoutes(ctx, path, lightness, scale) {
  const angle = (route) => {
    const [x, y] = [0, 1].map((axis) => route.reduce((sum, c) => sum + cities[c][axis], 0) / route.length - cities[0][axis]);
    return Math.atan2(y, x);
  };
  const routes = routesIn(path).sort((a, b) => angle(a) - angle(b));
  routes.forEach((route, i) => {
    ctx.strokeStyle = `oklch(${lightness} 0.15 ${(20 + i * 137.5) % 360})`;
    ctx.lineWidth = 3 / scale;
    drawLine(ctx, route);
    ctx.lineWidth = 1 / scale; // the way from and to the depot
    drawLine(ctx, [0, route[0]]);
    drawLine(ctx, [route.at(-1), 0]);
  });
}

function drawMap(canvas, result) {
  const ratio = devicePixelRatio || 1;
  const box = canvas.getBoundingClientRect();
  if (!box.width) return; // hidden
  canvas.width = Math.round(box.width * ratio);
  canvas.height = Math.round(box.height * ratio);
  const { scale, left, top } = view(canvas);
  const ctx = canvas.getContext("2d");
  const style = getComputedStyle(document.documentElement);
  ctx.setTransform(scale * ratio, 0, 0, scale * ratio, left * ratio, top * ratio);
  ctx.lineJoin = ctx.lineCap = "round";

  if (result) {
    const { path } = result.frames[frameOf(result)];
    if (isRouting()) drawRoutes(ctx, path, style.getPropertyValue("--route-lightness"), scale);
    else {
      ctx.strokeStyle = style.getPropertyValue("--tour");
      ctx.lineWidth = 2.5 / scale;
      drawLine(ctx, path, path.length === cities.length);
    }
  }

  ctx.fillStyle = style.getPropertyValue(isRouting() ? "--ink" : "--city");
  ctx.font = `${11 / scale}px system-ui, sans-serif`;
  cities.forEach(([x, y], i) => {
    ctx.beginPath();
    if (isRouting() && i === 0) ctx.rect(x - 7 / scale, y - 7 / scale, 14 / scale, 14 / scale);
    else ctx.arc(x, y, (isRouting() ? 3 : 4.5) / scale, 0, 2 * Math.PI);
    ctx.fill();
    if (isRouting() && i > 0 && cities.length <= 80) ctx.fillText(demands[i], x + 6 / scale, y - 5 / scale);
  });
}

function draw() {
  maps.forEach(({ canvas }, i) => drawMap(canvas, shown[i]));
}

// the square map is centred in the canvas, whatever its shape (in CSS pixels)
function view(canvas) {
  const { width, height } = canvas.getBoundingClientRect();
  const scale = Math.min(width, height) / SIZE;
  return { scale, left: (width - scale * SIZE) / 2, top: (height - scale * SIZE) / 2 };
}

function showFrame(index) {
  $("frame").value = index;
  maps.forEach(({ caption }, i) => {
    const result = shown[i];
    if (!result) return;
    const at = frameOf(result), { path, cost } = result.frames[at];
    const partial = !isRouting() && path.length < cities.length ? `, ${path.length} of ${cities.length} cities` : "";
    const vans = isRouting() ? `, ${routesIn(path).length} routes` : "";
    caption.textContent = `${result.algorithm.name}: length ${cost.toFixed(1)}${vans}, step ${at + 1} of ${result.frames.length}${partial}`;
  });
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
  const last = timelineSteps() - 1;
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

function show(next) {
  stop();
  shown = next;
  $("rival").hidden = $("race-note").hidden = shown.length < 2;
  const steps = timelineSteps();
  $("frame").max = Math.max(0, steps - 1);
  $("frame").disabled = $("play").disabled = steps < 2;
  if (reducedMotion.matches || steps < 2) showFrame(Math.max(0, steps - 1));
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
    if (shown.includes(result)) row.setAttribute("aria-current", "true");
    const button = document.createElement("button");
    button.type = "button";
    button.textContent = result.algorithm.name;
    button.onclick = () => show([result]);
    const gap = 100 * (finalCost(result) / best - 1);
    const texts = [finalCost(result).toFixed(1), gap < 0.005 ? "best" : `+${gap.toFixed(2)}%`,
                   result.ms < 1000 ? `${result.ms.toFixed(1)} ms` : `${(result.ms / 1000).toFixed(1)} s`];
    row.insertCell().append(button);
    for (const text of texts) row.insertCell().textContent = text;
    return row;
  }));
}

// ---------------------------------------------------------------- cities and controls

const randomDemand = () => 1 + Math.floor(Math.random() * 9);

// forgets the results: the cities or the problem changed
function reset() {
  if (race) cancel();
  results = [];
  $("caption").textContent = "No tour yet";
  show([]);
  refreshControls();
}

function setCities(next, nextDemands = next.map(randomDemand)) {
  cities = next;
  demands = nextDemands;
  shown = []; // they refer to the old cities
  reset();
}

function fillAlgorithms() {
  const options = () => (isRouting()
    ? ROUTING.map((a) => new Option(a.name, a.index))
    : [["Exact", (a) => a.exact], ["Heuristic", (a) => !a.exact]].map(([label, belongs]) => {
      const group = document.createElement("optgroup");
      group.label = label;
      group.append(...tspAlgorithms.filter(belongs).map((a) => new Option(a.name, a.index)));
      return group;
    }));
  $("algorithm").replaceChildren(...options());
  $("opponent").replaceChildren(new Option("Nobody", ""), ...options());
  $("algorithm").value = algorithms().find((a) => a.id === (isRouting() ? "ruin-recreate" : "2opt")).index;
}

const capacityIsValid = () => !isRouting() || $("capacity").checkValidity();

function refreshControls() {
  $("city-count").textContent = `(${cities.length} of at most ${maxCities})`;
  $("cvrp-options").hidden = !isRouting();
  const selects = [$("algorithm"), $("opponent")];
  for (const option of selects.flatMap((select) => [...select.options])) {
    if (option.value === "") continue;
    const { name, limit = maxCities } = byIndex(option.value);
    option.disabled = cities.length > limit;
    option.textContent = option.disabled ? `${name} (up to ${limit} cities)` : name;
  }
  const tooLarge = selects.some((select) => select.selectedOptions[0]?.disabled ?? true);
  $("run").disabled = race !== null || cities.length < 3 || tooLarge || !capacityIsValid();
  $("cancel").hidden = race === null;
  for (const select of selects) select.disabled = race !== null || tspAlgorithms.length === 0;
  if (tspAlgorithms.length && !race) {
    setStatus(cities.length < 3 ? "Add at least 3 cities."
      : tooLarge ? "Too many cities for this algorithm."
      : !capacityIsValid() ? "The capacity must be a whole number from 9 to 999." : "");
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

for (const { canvas } of maps) {
  canvas.addEventListener("click", (event) => {
    const box = canvas.getBoundingClientRect();
    const { scale, left, top } = view(canvas);
    const x = (event.clientX - box.left - left) / scale, y = (event.clientY - box.top - top) / scale;
    if (x < 0 || y < 0 || x > SIZE || y > SIZE) return;
    const hit = cities.findIndex(([cx, cy]) => Math.hypot(cx - x, cy - y) * scale < 10);
    const others = (_, i) => i !== hit;
    if (hit >= 0) setCities(cities.filter(others), demands.filter(others));
    else if (cities.length < maxCities) setCities([...cities, [x, y]], [...demands, randomDemand()]);
    else setStatus(`The demo takes at most ${maxCities} cities.`, true);
  });
}

$("random").onclick = () => {
  const input = $("random-n");
  const count = Math.min(maxCities, Math.max(3, Math.round(input.valueAsNumber) || 40));
  input.value = count;
  setCities(randomCities(count));
};
$("portugal").onclick = () => setCities(districtCapitals());
$("clear").onclick = () => setCities([]);
$("algorithm").onchange = $("opponent").onchange = refreshControls;
$("capacity").oninput = reset;
for (const radio of document.querySelectorAll("[name=problem]")) radio.onchange = () => { fillAlgorithms(); reset(); };
$("play").onclick = () => (playing ? stop() : play());
$("frame").oninput = () => { stop(); showFrame($("frame").valueAsNumber); };
const observer = new ResizeObserver(draw);
for (const { canvas } of maps) observer.observe(canvas);
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", draw);

// ---------------------------------------------------------------- solver

function startWorker() {
  worker = new Worker("worker.js");
  worker.onerror = () => finish("The solver could not be started.");
  worker.onmessage = ({ data }) => {
    if (data.type === "ready") {
      if (tspAlgorithms.length) return; // restarted after a cancel
      ({ algorithms: tspAlgorithms, maxCities } = data);
      fillAlgorithms();
      refreshControls();
    } else if (data.type === "solved") {
      const algorithm = race.waiting.shift();
      const result = { algorithm, frames: data.frames, ms: data.ms };
      race.done.push(result);
      results = [...results.filter((r) => r.algorithm !== algorithm), result];
      if (race.waiting.length) return runNext();
      const { done } = race;
      finish();
      show(done);
    } else finish(data.message);
  };
}

function runNext() {
  const [algorithm] = race.waiting;
  setStatus(`Running ${algorithm.name}…`);
  worker.postMessage({ algorithm: algorithm.index, problem: race.problem });
}

function finish(error) {
  race = null;
  refreshControls();
  if (error) setStatus(error, true);
}

function cancel() {
  worker.terminate();
  startWorker();
  finish();
}

$("run").onclick = () => {
  const chosen = [$("algorithm").value, $("opponent").value].filter((index) => index !== "").map(byIndex);
  const problem = { cities, seed: Math.floor(Math.random() * 2 ** 31) };
  if (isRouting()) Object.assign(problem, { capacity: $("capacity").valueAsNumber, demands });
  race = { waiting: [...new Set(chosen)], problem, done: [] };
  refreshControls();
  runNext();
};
$("cancel").onclick = cancel;

setCities(randomCities(40));
startWorker();
