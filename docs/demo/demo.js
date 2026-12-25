"use strict";

const PLAY_MS = 6000;    // longest playback, however many steps there are
const STEP_MS = 90;      // slowest pace per step

const $ = (id) => document.getElementById(id);
const reducedMotion = matchMedia("(prefers-reduced-motion: reduce)");

// The vehicle routing methods. (The others come from the solver.)
const ROUTING = [
  { index: 0, id: "savings", name: "Clarke-Wright Savings" },
  { index: 1, id: "ruin-recreate", name: "Ruin & Recreate" },
];

let cities = [];         // see problem.js. In vehicle routing the first one is the depot
let file = null;         // where the cities came from, if from a file
let country = null;      // the map with roads in use, if any
const loaded = {};       // those already fetched, by id
let results = [];        // { algorithm, frames, ms }, for the current scenario
let shown = [];          // the results on the maps: none, one, or two in a race
let playing = 0;         // requestAnimationFrame handle
let solvers = [];        // the algorithms of the C registry
let maxCities = 200;
let worker = null;
let race = null;         // while solving: { waiting: algorithms still to run, problem, done: results }
let seed;                // of the last run
let current = null;      // distances and time windows of the current scenario, computed when needed

const kind = () => document.querySelector("[name=problem]:checked").value;
const isRouting = () => KINDS[kind()].routes;
const scenario = () => ({ kind: kind(), cities, country, file, wind: $("wind").value, capacity: $("capacity").valueAsNumber });
const algorithms = () => (isRouting() ? ROUTING : KINDS[kind()].directed ? solvers.filter((a) => a.directed) : solvers);
const byIndex = (index) => algorithms().find((a) => a.index === Number(index));
const formatLength = (length) => (country ? `${length.toFixed(MAPS[country.id].isLocal ? 1 : 0)} km` : length.toFixed(file && !KINDS[kind()].directed && kind() !== "vrptw" ? 0 : 1));

// { d, windows }; throws an Error, for the user to read, if a customer is out of reach
function computed() {
  if (!current) {
    const now = scenario(), d = distances(now);
    current = { d, windows: KINDS[now.kind].timed && cities.length ? timeWindows(now, d) : null };
  }
  return current;
}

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

// the points between two cities: a straight line, or the road
function wayBetween(a, b) {
  const [from, to] = [cities[a], cities[b]];
  if (!country || a === b) return [[from.x, from.y], [to.x, to.y]];
  return roadBetween(country, from.place, to.place);
}

function drawArrow(ctx, points, size) {
  const at = Math.max(1, Math.floor(points.length / 2));
  const [[x1, y1], [x2, y2]] = [points[at - 1], points[at]];
  if (Math.hypot(x2 - x1, y2 - y1) < size && points.length === 2) return; // no room
  ctx.save();
  ctx.translate((x1 + x2) / 2, (y1 + y2) / 2);
  ctx.rotate(Math.atan2(y2 - y1, x2 - x1));
  ctx.beginPath();
  ctx.moveTo(size / 2, 0);
  ctx.lineTo(-size / 2, size / 2);
  ctx.lineTo(-size / 2, -size / 2);
  ctx.fill();
  ctx.restore();
}

function drawWay(ctx, path, close, arrowSize = 0) {
  const stops = close ? [...path, path[0]] : [...path];
  for (let i = 1; i < stops.length; i++) {
    const points = wayBetween(stops[i - 1], stops[i]);
    ctx.beginPath();
    for (const p of points) ctx.lineTo(...p);
    ctx.stroke();
    if (arrowSize) drawArrow(ctx, points, arrowSize);
  }
}

// Colours follow the angle at which a route leaves the depot, so that they stay put as routes change, and neighbours differ:
// around the depot, successive routes are most of a half turn of hue apart.
function drawRoutes(ctx, path, lightness, scale) {
  const angle = (route) => {
    const [x, y] = ["x", "y"].map((axis) => route.reduce((sum, c) => sum + cities[c][axis], 0) / route.length - cities[0][axis]);
    return Math.atan2(y, x);
  };
  const routes = routesIn(path).sort((a, b) => angle(a) - angle(b));
  routes.forEach((route, i) => {
    ctx.strokeStyle = `oklch(${lightness} 0.15 ${(20 + i * 137.5) % 360})`;
    ctx.lineWidth = 3 / scale;
    drawWay(ctx, route);
    ctx.lineWidth = 1.2 / scale; // the way from and to the depot
    drawWay(ctx, [0, route[0]]);
    drawWay(ctx, [route.at(-1), 0]);
  });
}

function drawCountry(ctx, style, scale) {
  ctx.beginPath();
  for (const outline of country.outlines) {
    ctx.moveTo(outline[0], outline[1]);
    for (let i = 2; i < outline.length; i += 2) ctx.lineTo(outline[i], outline[i + 1]);
    ctx.closePath();
  }
  ctx.fillStyle = style.getPropertyValue("--land");
  ctx.fill();
  ctx.strokeStyle = style.getPropertyValue("--line");
  ctx.lineWidth = 1 / scale;
  ctx.stroke();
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
  if (country) drawCountry(ctx, style, scale);

  if (result) {
    const { path } = result.frames[frameOf(result)];
    if (isRouting()) drawRoutes(ctx, path, style.getPropertyValue("--route-lightness"), scale);
    else {
      ctx.strokeStyle = ctx.fillStyle = style.getPropertyValue("--tour");
      ctx.lineWidth = 2.5 / scale;
      drawWay(ctx, path, path.length === cities.length, KINDS[kind()].directed ? 10 / scale : 0);
    }
  }

  ctx.font = `${11 / scale}px system-ui, sans-serif`;
  const dot = (x, y, radius) => { ctx.beginPath(); ctx.arc(x, y, radius / scale, 0, 2 * Math.PI); };
  if (country) { // those not chosen
    ctx.strokeStyle = style.getPropertyValue("--muted");
    ctx.lineWidth = 1.2 / scale;
    const chosen = new Set(cities.map((c) => c.place));
    country.cities.forEach(({ x, y }, place) => { if (!chosen.has(place)) { dot(x, y, 3.5); ctx.stroke(); } });
  }
  cities.forEach(({ x, y }, i) => {
    ctx.fillStyle = style.getPropertyValue(isRouting() ? "--ink" : "--city");
    if (isRouting() && i === 0) { ctx.beginPath(); ctx.rect(x - 7 / scale, y - 7 / scale, 14 / scale, 14 / scale); }
    else dot(x, y, isRouting() ? 3 : 4.5);
    ctx.fill();
  });
  drawLabels(ctx, style, scale);
}

// What to write beside a city, from the most complete text to the shortest
function labelsOf(i, now) {
  const name = country ? [cityName(now, i)] : [];
  if (!isRouting() || i === 0) return name.length ? [name[0]] : [];
  const demand = String(cities[i].demand), windows = current?.windows;
  const times = windows ? [`${clock(now, windows.ready[i])}\u2013${clock(now, windows.due[i])}`] : [];
  return [[...name, demand, ...times], [...name, demand], name.length ? name : [demand]].map((parts) => parts.join(" \u00b7 "));
}

// Each label goes where it covers no city and no other label, or is left out. The itinerary has them all.
function drawLabels(ctx, style, scale) {
  const now = scenario(), height = 12 / scale, gap = 7 / scale, r = 4 / scale;
  const { left, top } = view(ctx.canvas);
  const [minX, minY, maxX, maxY] = [-left / scale, -top / scale, SIZE + left / scale, SIZE + top / scale];
  const taken = cities.map(({ x, y }) => [x - r, y - r, x + r, y + r]);
  const isFree = ([x1, y1, x2, y2]) => x1 >= minX && y1 >= minY && x2 <= maxX && y2 <= maxY
    && taken.every(([a1, b1, a2, b2]) => x2 <= a1 || x1 >= a2 || y2 <= b1 || y1 >= b2);
  ctx.textAlign = "left";
  ctx.textBaseline = "middle";
  ctx.strokeStyle = style.getPropertyValue(country ? "--land" : "--surface"); // outlined, to stay readable over the lines
  ctx.fillStyle = style.getPropertyValue("--ink");
  ctx.lineWidth = 2 / scale;
  cities.forEach(({ x, y }, i) => {
    for (const text of labelsOf(i, now)) {
      const width = ctx.measureText(text).width;
      const box = [[x + gap, y], [x - gap - width, y], [x - width / 2, y - height], [x - width / 2, y + height]]
        .map(([x1, middle]) => [x1, middle - height / 2, x1 + width, middle + height / 2]).find(isFree);
      if (!box) continue;
      taken.push(box);
      ctx.strokeText(text, box[0], box[1] + height / 2);
      ctx.fillText(text, box[0], box[1] + height / 2);
      return;
    }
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
    caption.textContent = `${result.algorithm.name}: length ${formatLength(cost)}${vans}, step ${at + 1} of ${result.frames.length}${partial}`;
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
  renderItinerary();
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
    const texts = [formatLength(finalCost(result)), gap < 0.005 ? "best" : `+${gap.toFixed(2)}%`,
                   result.ms < 1000 ? `${result.ms.toFixed(1)} ms` : `${(result.ms / 1000).toFixed(1)} s`];
    row.insertCell().append(button);
    for (const text of texts) row.insertCell().textContent = text;
    return row;
  }));
}

// The final solution of the first map, in words
function renderItinerary() {
  $("itinerary").hidden = shown.length === 0;
  if (!shown.length) return;
  const now = scenario(), { d, windows } = computed(), { path } = shown[0].frames.at(-1);
  const name = (c) => cityName(now, c);
  $("itinerary-of").textContent = shown[0].algorithm.name;
  const lines = isRouting()
    ? routesIn(path).map((route) => {
      const times = windows && schedule(route, d, cities.length, windows);
      const load = route.reduce((sum, c) => sum + cities[c].demand, 0);
      return `${route.map((c, i) => name(c) + (times ? ` (${clock(now, times[i])})` : "")).join(" → ")}. Load ${load}.`;
    })
    : [[...path, path[0]].map(name).join(" → ")];
  $("itinerary-lines").replaceChildren(...lines.map((line) => Object.assign(document.createElement("li"), { textContent: line })));
}

// ---------------------------------------------------------------- cities and controls

// forgets the results: the cities or the problem changed
function reset() {
  if (race) cancel();
  results = [];
  shown = []; // they refer to the old cities
  current = null;
  $("caption").textContent = "No tour yet";
  refreshControls();
  show([]);
}

function setCities(next, nextFile = null) {
  cities = next;
  file = nextFile;
  reset();
}

function fillAlgorithms() {
  const options = () => {
    const grouped = [["Exact", (a) => a.exact], ["Heuristic", (a) => !a.exact]].map(([label, belongs]) => {
      const group = document.createElement("optgroup");
      group.label = label;
      group.append(...algorithms().filter(belongs).map((a) => new Option(a.name, a.index)));
      return group;
    });
    return isRouting() ? ROUTING.map((a) => new Option(a.name, a.index)) : grouped;
  };
  $("algorithm").replaceChildren(...options());
  $("opponent").replaceChildren(new Option("Nobody", ""), ...options());
  $("algorithm").value = algorithms().find((a) => a.id === { tsp: "2opt", atsp: "ils" }[kind()] || a.id === "ruin-recreate").index;
}

// why the scenario cannot be solved as it is; "" if it can
function obstacle(tooLarge) {
  if (cities.length < 3) return "Add at least 3 cities.";
  if (tooLarge) return "Too many cities for this algorithm.";
  if (isRouting()) {
    if (!$("capacity").checkValidity() || Number.isNaN($("capacity").valueAsNumber)) return "The capacity must be a whole number, 1 or more.";
    const largest = Math.max(...cities.slice(1).map((c) => c.demand));
    if ($("capacity").valueAsNumber < largest) return `One city ordered ${largest}, more than a van can take.`;
  }
  try { computed(); } catch (error) { return error.message; }
  return "";
}

function refreshControls() {
  const limit = country ? country.cities.length : maxCities;
  $("city-count").textContent = `(${cities.length} of at most ${limit})`;
  $("random-n").max = limit;
  $("cvrp-options").hidden = !isRouting();
  $("times-hint").hidden = !KINDS[kind()].timed;
  const days = daysOf({ country });
  $("times-back").textContent = days > 1 ? `by the end of day ${days}, driving day and night` : "by 24:00";
  $("wind-options").hidden = !KINDS[kind()].directed || country !== null;
  $("road-hint").hidden = !KINDS[kind()].directed || country === null;
  $("road-options").hidden = $("attribution").hidden = country === null;
  if (country) {
    $("main-places").textContent = MAPS[country.id].mainLabel;
    $("ferries").hidden = !MAPS[country.id].ferries;
  }
  $("open-hint").hidden = country !== null;
  $("download").disabled = $("copy-link").disabled = cities.length < 3;

  const selects = [$("algorithm"), $("opponent")];
  for (const option of selects.flatMap((select) => [...select.options])) {
    if (option.value === "") continue;
    const { name, limit: most = maxCities } = byIndex(option.value);
    option.disabled = cities.length > most;
    option.textContent = option.disabled ? `${name} (up to ${most} cities)` : name;
  }
  const problem = obstacle(selects.some((select) => select.selectedOptions[0]?.disabled ?? true));
  $("run").disabled = race !== null || problem !== "";
  $("cancel").hidden = race === null;
  for (const select of selects) select.disabled = race !== null || solvers.length === 0;
  if (solvers.length && !race) setStatus(problem);
}

function setStatus(text, isError = false) {
  $("status").textContent = text;
  $("status").classList.toggle("error", isError);
}

async function loadMap(id) {
  if (!loaded[id]) {
    const response = await fetch(`maps/${id}.json`);
    if (!response.ok) throw new Error(`The map could not be loaded (HTTP ${response.status}).`);
    loaded[id] = { ...await response.json(), id };
  }
  $("attribution").textContent = loaded[id].attribution;
  return loaded[id];
}

const places = (count) => Array.from({ length: count }, (_, place) => placeCity(country, place));

async function setMap(name) {
  try {
    const next = name === "open" ? null : await loadMap(name);
    if ($("place").value !== name) return; // changed again while loading
    country = next;
    setCities(country ? places(MAPS[name].main) : randomCities(40));
  } catch (error) {
    $("place").value = country?.id ?? "open";
    setStatus(error.message, true);
  }
}

for (const { canvas } of maps) {
  canvas.addEventListener("click", (event) => {
    const box = canvas.getBoundingClientRect();
    const { scale, left, top } = view(canvas);
    const x = (event.clientX - box.left - left) / scale, y = (event.clientY - box.top - top) / scale;
    if (x < 0 || y < 0 || x > SIZE || y > SIZE) return;
    const nearest = (points) => points.reduce((best, p, i) => {
      const pixels = Math.hypot(p.x - x, p.y - y) * scale;
      return pixels < best.pixels ? { i, pixels } : best;
    }, { i: -1, pixels: country ? 16 : 10 }).i;

    if (country) {
      const place = nearest(country.cities);
      if (place < 0) return;
      const isChosen = cities.some((c) => c.place === place);
      return setCities(isChosen ? cities.filter((c) => c.place !== place) : [...cities, placeCity(country, place)]);
    }
    const hit = nearest(cities);
    if (hit >= 0) return setCities(cities.filter((_, i) => i !== hit), file);
    if (cities.length >= maxCities) return setStatus(`The demo takes at most ${maxCities} cities.`, true);
    const onFile = file && { // to the nearest whole unit
      fileX: Math.round(file.centreX + (x - SIZE / 2) / file.scale),
      fileY: Math.round(file.centreY - (y - SIZE / 2) / file.scale),
    };
    setCities([...cities, newCity(x, y, onFile ?? {})], file);
  });
}

$("random").onclick = () => {
  const input = $("random-n"), limit = Number(input.max);
  const count = Math.min(limit, Math.max(3, Math.round(input.valueAsNumber) || 40));
  input.value = count;
  if (!country) return setCities(randomCities(count));
  const shuffled = places(country.cities.length).map((c) => [Math.random(), c]).sort((a, b) => a[0] - b[0]);
  setCities(shuffled.slice(0, count).map(([, c]) => c));
};
$("main-places").onclick = () => setCities(places(MAPS[country.id].main));
$("all-places").onclick = () => setCities(places(country.cities.length));
$("clear").onclick = () => setCities([]);
$("algorithm").onchange = $("opponent").onchange = refreshControls;
$("capacity").oninput = $("wind").onchange = reset;
for (const radio of document.querySelectorAll("[name=problem]")) radio.onchange = () => { fillAlgorithms(); reset(); };
$("place").append(...Object.entries(MAPS).map(([id, { name }]) => new Option(`${name}, by road`, id)));
$("place").onchange = () => setMap($("place").value);
$("play").onclick = () => (playing ? stop() : play());
$("frame").oninput = () => { stop(); showFrame($("frame").valueAsNumber); };
const observer = new ResizeObserver(draw);
for (const { canvas } of maps) observer.observe(canvas);
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", draw);

// ---------------------------------------------------------------- links and files

$("copy-link").onclick = async () => {
  const id = (select) => (select.value === "" ? undefined : byIndex(select.value).id);
  const link = new URL(location.href);
  link.hash = toLink({ scenario: scenario(), algorithm: id($("algorithm")), opponent: id($("opponent")), seed });
  history.replaceState(null, "", link);
  try {
    await navigator.clipboard.writeText(link.href);
    setStatus("Link copied.");
  } catch { // no permission, or not a secure page
    setStatus("The link is now in the address bar, for you to copy.");
  }
};

// Shows what the address describes, if it describes anything, and solves it.
async function openLink() {
  if (!location.hash.includes("problem=")) return;
  try {
    const text = location.hash.slice(1), id = roadMapIn(text);
    const link = fromLink(text, id && await loadMap(id), maxCities);
    adopt(link.scenario);
    const choose = (select, id) => {
      const algorithm = algorithms().find((a) => a.id === id);
      if (algorithm) select.value = algorithm.index;
    };
    choose($("algorithm"), link.algorithm);
    choose($("opponent"), link.opponent);
    refreshControls();
    if (link.seed !== undefined && !$("run").disabled) solve(link.seed);
  } catch (error) {
    setStatus(error.message, true);
  }
}

function adopt({ kind: nextKind, cities: nextCities, country: nextCountry = null, file: nextFile = null, wind, capacity }) {
  document.querySelector(`[name=problem][value=${nextKind}]`).checked = true;
  $("place").value = nextCountry?.id ?? "open";
  if (wind) $("wind").value = wind;
  if (capacity) $("capacity").value = capacity;
  country = nextCountry;
  fillAlgorithms();
  setCities(nextCities, nextFile);
}
addEventListener("hashchange", openLink);

$("open-file").onclick = () => $("file").click();
$("file").onchange = async () => {
  const [chosen] = $("file").files;
  $("file").value = ""; // so that choosing it again counts as a change
  if (!chosen) return;
  try {
    if (chosen.size > 1e6) throw new Error("This file is too big.");
    adopt(readFile(await chosen.text(), maxCities));
  } catch (error) {
    setStatus(error.message, true);
  }
};

$("download").onclick = () => {
  try {
    const { name, text } = writeFile(scenario());
    const url = URL.createObjectURL(new Blob([text], { type: "text/plain" }));
    Object.assign(document.createElement("a"), { href: url, download: name }).click();
    URL.revokeObjectURL(url);
  } catch (error) {
    setStatus(error.message, true);
  }
};

// ---------------------------------------------------------------- solver

function startWorker() {
  worker = new Worker("worker.js");
  worker.onerror = () => finish("The solver could not be started.");
  worker.onmessage = ({ data }) => {
    if (data.type === "ready") {
      if (solvers.length) return; // restarted after a cancel
      ({ algorithms: solvers, maxCities } = data);
      fillAlgorithms();
      refreshControls();
      openLink();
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

function solve(nextSeed) {
  seed = nextSeed;
  const chosen = [$("algorithm").value, $("opponent").value].filter((index) => index !== "").map(byIndex);
  const { d, windows } = computed();
  const problem = { n: cities.length, distances: d, directed: KINDS[kind()].directed, seed };
  if (isRouting()) Object.assign(problem, { capacity: $("capacity").valueAsNumber, demands: cities.map((c, i) => (i ? c.demand : 0)), windows });
  race = { waiting: [...new Set(chosen)], problem, done: [] };
  refreshControls();
  runNext();
}
$("run").onclick = () => solve(digit(2 ** 31));
$("cancel").onclick = cancel;

setCities(randomCities(40));
startWorker();
