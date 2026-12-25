// Draws history.json, which tools/benchmark.py writes: [{ date, commit, results: { algorithm: { instance: { gap, best, worst, seconds, runs } } } }], oldest first.
"use strict";

const NAMES = {
  nn: "Nearest Neighbour", greedy: "Greedy", "nearest-ins": "Nearest Insertion", "farthest-ins": "Farthest Insertion", savings: "Clarke-Wright Savings",
  christofides: "Christofides", "2opt": "2-Opt", oropt: "Or-Opt", "3opt": "3-Opt", lk: "Lin-Kernighan", tabu: "Tabu Search", sa: "Simulated Annealing",
  aco: "Ant Colony", grasp: "GRASP", ispo: "ISPO", ga: "Genetic Algorithm", ils: "Iterated Local Search", bnc: "Branch & Cut",
};
const $ = (id) => document.getElementById(id);
const nameOf = (id) => NAMES[id] ?? id;
const percent = (gap) => (gap < 0.005 ? "0%" : `${gap.toFixed(2)}%`);
const duration = (s) => (s < 1e-3 ? `${(s * 1e6).toFixed(0)} µs` : s < 1 ? `${(s * 1000).toFixed(s < 0.01 ? 1 : 0)} ms` : `${s.toFixed(1)} s`);
const day = (date) => new Date(date).toLocaleDateString("en-GB", { day: "numeric", month: "short", year: "numeric" });

let runs = [];

// ---------------------------------------------------------------- drawing

function svg(tag, attributes = {}, text) {
  const element = document.createElementNS("http://www.w3.org/2000/svg", tag);
  for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
  if (text !== undefined) element.textContent = text;
  return element;
}

function showTooltip(target, title, lines) {
  const tooltip = $("tooltip");
  tooltip.replaceChildren(Object.assign(document.createElement("strong"), { textContent: title }),
    ...lines.map((line) => Object.assign(document.createElement("div"), { textContent: line })));
  tooltip.hidden = false;
  const box = target.getBoundingClientRect();
  const left = Math.min(box.left + box.width / 2 + 14, document.documentElement.clientWidth - tooltip.offsetWidth - 8);
  tooltip.style.left = `${Math.max(8, left) + scrollX}px`;
  tooltip.style.top = `${Math.max(8, box.top - tooltip.offsetHeight - 6) + scrollY}px`;
}
const hideTooltip = () => { $("tooltip").hidden = true; };

function addTooltip(target, title, lines) {
  target.addEventListener("pointerenter", () => showTooltip(target, title, lines));
  target.addEventListener("focus", () => showTooltip(target, title, lines));
  target.addEventListener("pointerleave", hideTooltip);
  target.addEventListener("blur", hideTooltip);
}

// about `count` round values from 0 to at least max
function roundTicks(max, count = 5) {
  const rough = (max || 1) / count, power = 10 ** Math.floor(Math.log10(rough));
  const step = [1, 2, 5, 10].map((m) => m * power).find((s) => s >= rough);
  return Array.from({ length: Math.ceil((max || 1) / step - 1e-9) + 1 }, (_, i) => i * step);
}

function frame(container, height) {
  const width = Math.max(280, container.clientWidth);
  const root = svg("svg", { viewBox: `0 0 ${width} ${height}`, height, role: "group" });
  container.replaceChildren(root);
  return { root, width, height, left: 56, right: width - 18, top: 16, bottom: height - 44 };
}

function drawRows(f, ticks, y, format) {
  for (const tick of ticks) {
    f.root.append(svg("line", { class: "grid", x1: f.left, x2: f.right, y1: y(tick), y2: y(tick) }),
      svg("text", { x: f.left - 8, y: y(tick) + 4, "text-anchor": "end" }, format(tick)));
  }
}

function drawScatter(instance, chosen) {
  const points = Object.entries(runs.at(-1).results).filter(([, by]) => by[instance]).map(([id, by]) => ({ id, ...by[instance] }));
  const f = frame($("scatter"), 440);
  const seconds = points.map((p) => Math.max(p.seconds, 1e-6));
  const low = Math.floor(Math.log10(Math.min(...seconds))), high = Math.max(low + 1, Math.ceil(Math.log10(Math.max(...seconds))));
  const ticks = roundTicks(Math.max(...points.map((p) => p.gap)));
  const x = (s) => f.left + 12 + ((Math.log10(Math.max(s, 1e-6)) - low) / (high - low)) * (f.right - f.left - 12);
  const y = (gap) => f.bottom - (gap / ticks.at(-1)) * (f.bottom - f.top);

  drawRows(f, ticks, y, (t) => `${Number(t.toPrecision(3))}%`);
  for (let e = low; e <= high; e++) f.root.append(svg("text", { x: x(10 ** e), y: f.bottom + 18, "text-anchor": e === high ? "end" : "middle" }, duration(10 ** e).replace(".0", "")));
  f.root.append(svg("text", { x: f.right, y: f.bottom + 36, "text-anchor": "end" }, "Average time (each step is 10 times longer)"));

  // names go beside their points, where they cover nothing; the tooltip and the table have the rest
  const taken = points.map((p) => [x(p.seconds) - 6, y(p.gap) - 6, x(p.seconds) + 6, y(p.gap) + 6]);
  const ordered = [...points].sort((a, b) => (b.id === chosen) - (a.id === chosen) || a.gap - b.gap);
  const names = [];
  for (const p of ordered) {
    const text = svg("text", { class: "name" }, nameOf(p.id));
    f.root.append(text);
    const width = text.getComputedTextLength(), [px, py] = [x(p.seconds), y(p.gap)];
    const spot = [[px + 9, py - 7], [px - 9 - width, py - 7], [px - width / 2, py - 22], [px - width / 2, py + 8], [px + 5, py - 20], [px - 5 - width, py - 20]]
      .map(([x1, y1]) => [x1, y1, x1 + width, y1 + 14])
      .find(([x1, y1, x2, y2]) => x1 >= f.left && x2 <= f.width - 4 && y1 >= 0 && y2 <= f.bottom + 4
        && taken.every(([a1, b1, a2, b2]) => x2 <= a1 || x1 >= a2 || y2 <= b1 || y1 >= b2));
    text.remove();
    if (!spot) continue;
    taken.push(spot);
    text.setAttribute("x", spot[0]);
    text.setAttribute("y", spot[1] + 11);
    names.push(text);
  }
  f.root.append(...names);

  for (const p of [...ordered].reverse()) {
    const group = svg("g"), at = { cx: x(p.seconds), cy: y(p.gap) };
    const label = `${nameOf(p.id)}: ${percent(p.gap)} above the optimum in ${duration(p.seconds)}`;
    const hit = svg("circle", { class: "hit", ...at, r: 12, tabindex: 0, role: "button", "aria-label": label, "aria-pressed": p.id === chosen });
    const spread = p.runs > 1 ? [`From ${percent(p.best)} to ${percent(p.worst)} in ${p.runs} runs`] : [];
    addTooltip(hit, nameOf(p.id), [`${percent(p.gap)} above the optimum`, ...spread, duration(p.seconds)]);
    const choose = () => { $("algorithm").value = p.id; hideTooltip(); draw(); };
    hit.addEventListener("click", choose);
    hit.addEventListener("keydown", (event) => { if (event.key === "Enter" || event.key === " ") { event.preventDefault(); choose(); $("algorithm").focus(); } });
    group.append(svg("circle", { class: p.id === chosen ? "dot chosen" : "dot", ...at, r: 6 }), hit);
    f.root.append(group);
  }
}

function drawTrend(container, series, valueOf, format, label) {
  const f = frame(container, 220);
  const ticks = roundTicks(Math.max(...series.map((p) => valueOf(p))), 4);
  const times = series.map((p) => Date.parse(p.date)), [first, last] = [times[0], times.at(-1)];
  const x = (i) => (last > first ? f.left + 12 + ((times[i] - first) / (last - first)) * (f.right - f.left - 24) : (f.left + f.right) / 2);
  const y = (v) => f.bottom - (v / ticks.at(-1)) * (f.bottom - f.top);
  drawRows(f, ticks, y, format);
  f.root.append(svg("text", { x: x(0), y: f.bottom + 20, "text-anchor": last > first ? "start" : "middle" }, day(series[0].date)));
  if (last > first) f.root.append(svg("text", { x: f.right, y: f.bottom + 20, "text-anchor": "end" }, day(series.at(-1).date)));
  f.root.append(svg("polyline", { class: "data", points: series.map((p, i) => `${x(i)},${y(valueOf(p))}`).join(" ") }));

  // the pointer, or the arrow keys, pick the nearest night
  const cross = svg("line", { class: "cross", y1: f.top, y2: f.bottom, visibility: "hidden" });
  const dot = svg("circle", { class: "dot chosen", r: 5 });
  const area = svg("rect", { class: "hit", x: f.left, y: f.top, width: f.right - f.left, height: f.bottom - f.top, tabindex: 0, role: "slider", "aria-label": label, "aria-valuemin": 0, "aria-valuemax": series.length - 1 });
  let at = series.length - 1;
  const move = (i, isShown) => {
    at = Math.min(series.length - 1, Math.max(0, i));
    for (const [key, value] of [["cx", x(at)], ["cy", y(valueOf(series[at]))]]) dot.setAttribute(key, value);
    cross.setAttribute("x1", x(at));
    cross.setAttribute("x2", x(at));
    cross.setAttribute("visibility", isShown ? "visible" : "hidden");
    area.setAttribute("aria-valuenow", at);
    area.setAttribute("aria-valuetext", `${day(series[at].date)}: ${format(valueOf(series[at]))}`);
    if (isShown) showTooltip(dot, format(valueOf(series[at])), [day(series[at].date), ...(series[at].commit ? [`Commit ${series[at].commit.slice(0, 7)}`] : [])]);
    else hideTooltip();
  };
  f.root.append(cross, dot, area);
  area.addEventListener("pointermove", (event) => {
    const px = event.clientX - f.root.getBoundingClientRect().left;
    move(series.reduce((best, _, i) => (Math.abs(x(i) - px) < Math.abs(x(best) - px) ? i : best), 0), true);
  });
  area.addEventListener("pointerleave", () => move(series.length - 1, false));
  area.addEventListener("focus", () => move(at, true));
  area.addEventListener("blur", () => move(series.length - 1, false));
  area.addEventListener("keydown", (event) => {
    const step = { ArrowLeft: -1, ArrowDown: -1, ArrowRight: 1, ArrowUp: 1 }[event.key];
    if (step) { event.preventDefault(); move(at + step, true); }
  });
  move(at, false);
}

function drawTable() {
  const { results } = runs.at(-1), instances = [...$("instance").options].map((o) => o.value);
  const cell = (tag, text, attributes = {}) => {
    const element = Object.assign(document.createElement(tag), { textContent: text });
    for (const [key, value] of Object.entries(attributes)) element.setAttribute(key, value);
    return element;
  };
  const row = (cells) => { const tr = document.createElement("tr"); tr.append(...cells); return tr; };
  const head = document.createElement("thead"), body = document.createElement("tbody");
  head.append(row([cell("th", "Algorithm", { scope: "col" }), ...instances.map((i) => {
    const th = cell("th", i, { scope: "col" });
    th.append(cell("span", i.match(/\d+$/)?.[0] ?? ""));
    return th;
  })]));
  const average = ([, by]) => Object.values(by).reduce((sum, r) => sum + r.gap, 0) / Object.keys(by).length;
  for (const [id, by] of Object.entries(results).sort((a, b) => average(a) - average(b))) {
    body.append(row([cell("th", nameOf(id), { scope: "row" }), ...instances.map((i) => {
      const td = cell("td", by[i] ? percent(by[i].gap) : "");
      if (by[i]) td.style.background = `rgb(var(--heat) / ${(Math.min(1, by[i].gap / 25) * 0.5).toFixed(3)})`;
      return td;
    })]));
  }
  $("table").replaceChildren(head, body);
}

function draw() {
  const instance = $("instance").value;
  // the algorithm may not take instances of this size
  for (const option of $("algorithm").options) option.disabled = !runs.at(-1).results[option.value][instance];
  if ($("algorithm").selectedOptions[0].disabled) $("algorithm").value = "ils";
  const algorithm = $("algorithm").value;
  $("scatter-title").textContent = `Quality and time on ${instance}`;
  $("trend-title").textContent = `${nameOf(algorithm)} on ${instance}, night by night`;
  const series = runs.filter((r) => r.results[algorithm]?.[instance]).map((r) => ({ date: r.date, commit: r.commit, ...r.results[algorithm][instance] }));
  $("trend-note").textContent = series.length > 1
    ? "The runs repeat the same random numbers, so the quality only changes when the code does. Times also depend on the machine of that night."
    : "Only one night so far.";
  drawScatter(instance, algorithm);
  drawTrend($("trend-gap"), series, (p) => p.gap, percent, "Percentage above the optimum, by night");
  drawTrend($("trend-time"), series, (p) => p.seconds, duration, "Time, by night");
}

async function start() {
  const response = await fetch("history.json");
  if (response.status === 404) throw new Error("There are no results yet. They are published every night.");
  if (!response.ok) throw new Error(`The results could not be loaded (HTTP ${response.status}).`);
  runs = await response.json();
  const { results, date, commit } = runs.at(-1);
  $("when").textContent = `Last run: ${day(date)}${commit ? `, commit ${commit.slice(0, 7)}` : ""}.`;
  $("instance").replaceChildren(...Object.keys(results.ils).map((id) => new Option(id)));
  $("instance").value = "kroA100";
  $("algorithm").replaceChildren(...Object.keys(results).map((id) => new Option(nameOf(id), id)));
  $("algorithm").value = "ils";
  document.querySelector("main").hidden = false;
  drawTable();
  draw();
  $("instance").onchange = $("algorithm").onchange = draw;
  let width = innerWidth;
  addEventListener("resize", () => { if (innerWidth !== width) { width = innerWidth; draw(); } });
}
start().catch((error) => { $("when").textContent = error.message; });
