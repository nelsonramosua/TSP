// What to solve: cities, distances, orders and time windows; and turning them into links and files, and back.
"use strict";

const SIZE = 1000;          // the map is SIZE x SIZE units
const MARGIN = 30;          // kept free around generated cities
const DAY_START = 6;        // o'clock
const DAY_HOURS = 18;
const SERVICE_HOURS = 0.25; // at each customer
const WINDOW_HOURS = 3;
const WIND_EFFECT = 0.4;    // sailing with the wind is this much cheaper, and against it this much dearer
const WINDS = { N: [0, 1], NE: [-1, 1], E: [-1, 0], SE: [-1, -1], S: [0, -1], SW: [1, -1], W: [1, 0], NW: [1, 1] }; // where the wind *from* there blows to; y points down

// The maps with roads, made by tools/make_demo_maps.py.
//   main    a smaller choice of cities: how many (they come first in the file), and what to call them
//   days    how long deliveries at set times may take: enough to go anywhere and return
//   ferries whether some roads take one
//   speed   in km/h, if not 90
//   isLocal whether distances are short enough to show their decimals
const MAPS = {
  "oliveira-do-bairro": { name: "Oliveira do Bairro", main: 6, mainLabel: "City and towns", days: 1, speed: 45, isLocal: true },
  aveiro: { name: "Aveiro district", main: 19, mainLabel: "Municipal seats", days: 1, speed: 60, isLocal: true },
  portugal: { name: "Portugal", main: 18, mainLabel: "District capitals", days: 1 },
  iberia: { name: "Iberian Peninsula", main: 15, mainLabel: "Largest cities", days: 2 },
  france: { name: "France", main: 13, mainLabel: "Regional capitals and Nice", days: 2 },
  italy: { name: "Italy", main: 19, mainLabel: "Regional capitals", days: 2, ferries: true },
  europe: { name: "Europe", main: 25, mainLabel: "EU capitals", days: 6, ferries: true },
};

// The kinds of problem
const KINDS = {
  tsp: { routes: false, directed: false, timed: false },
  atsp: { routes: false, directed: true, timed: false },
  cvrp: { routes: true, directed: false, timed: false },
  vrptw: { routes: true, directed: false, timed: true },
};

// A city is { x, y } on the map, plus:
//   demand      what it orders, 1 to 9
//   moment      when it wants it, 0 to 35: from as early as possible to as late as possible
//   place       on the maps with roads only: its index in the map's cities
//   fileX/fileY from a file only: its coordinates there
const digit = (limit) => Math.floor(Math.random() * limit);
const newCity = (x, y, more = {}) => ({ x: Math.round(x), y: Math.round(y), demand: 1 + digit(9), moment: digit(36), ...more });

function randomCities(count) {
  const coordinate = () => MARGIN + Math.random() * (SIZE - 2 * MARGIN);
  return Array.from({ length: count }, () => newCity(coordinate(), coordinate()));
}

const placeCity = (country, place, more) => ({ ...newCity(0, 0, more), x: country.cities[place].x, y: country.cities[place].y, place });

// ---------------------------------------------------------------- distances

// scenario: { kind, cities, country (a map with roads: its file in maps/, plus its id in MAPS; or null), file ({ name, scale }, or null), wind, capacity }

// n*n distances, from row to column. In kilometres on the maps with roads, in the file's units for a file, and otherwise in map units.
function distances({ kind, cities, country, file, wind }) {
  const n = cities.length, result = new Float64Array(n * n);
  const { directed, timed } = KINDS[kind];
  const [windX, windY] = WINDS[wind].map((c) => c / Math.hypot(...WINDS[wind]));
  cities.forEach((a, i) => cities.forEach((b, j) => {
    if (i === j) return;
    let d;
    if (country) {
      const there = country.km[a.place][b.place], back = country.km[b.place][a.place];
      d = directed ? there : (there + back) / 2;
    } else {
      d = file ? Math.hypot(a.fileX - b.fileX, a.fileY - b.fileY) : Math.hypot(a.x - b.x, a.y - b.y);
      if (file && !timed) d = Math.round(d); // as TSPLIB defines EUC_2D (but Solomon's instances do not round)
      const length = Math.hypot(b.x - a.x, b.y - a.y);
      if (directed && length > 0) d *= 1 - WIND_EFFECT * ((b.x - a.x) * windX + (b.y - a.y) * windY) / length;
    }
    result[i * n + j] = d;
  }));
  return result;
}

// Distance covered in an hour. On the open map, crossing it takes 5 hours.
const speed = ({ country, file }) => (country ? MAPS[country.id].speed ?? 90 : (SIZE / 5) / (file ? file.scale : 1));

// The points of the road between two places, from the first to the second. The map has each road once, for a < b, as text (see polyline() in make_demo_maps.py).
function roadBetween(country, a, b) {
  const [low, high] = [Math.min(a, b), Math.max(a, b)], n = country.cities.length;
  const text = country.roads[low * n - (low * (low + 1)) / 2 + high - low - 1];
  const points = [], at = [0, 0];
  for (let i = 0; i < text.length;) {
    for (const axis of [0, 1]) {
      let value = 0, shift = 0, digit;
      do {
        digit = text.charCodeAt(i++) - 63;
        value |= (digit & 31) << shift;
        shift += 5;
      } while (digit >= 32);
      at[axis] += value & 1 ? ~(value >> 1) : value >> 1;
    }
    points.push([...at]);
  }
  return a < b ? points : points.reverse();
}

const daysOf = ({ country }) => (country ? MAPS[country.id].days : 1);

// When each customer may be served, in distance units since the start of the day (the solver takes time and distance as the same).
// A window always leaves time to get there from the depot, and back.
function timeWindows(scenario, d) {
  const n = scenario.cities.length, perHour = speed(scenario);
  const days = daysOf(scenario), day = (DAY_HOURS + 24 * (days - 1)) * perHour;
  const stay = SERVICE_HOURS * perHour, half = ((WINDOW_HOURS * days) / 2) * perHour; // longer trips, longer windows
  const ready = new Float64Array(n), due = new Float64Array(n).fill(day), service = new Float64Array(n);
  for (let c = 1; c < n; c++) {
    const earliest = d[c], latest = day - stay - d[c * n];
    if (latest < earliest) throw new Error(`${cityName(scenario, c)} is too far from the depot to go and return in time.`);
    const middle = earliest + (scenario.cities[c].moment / 35) * (latest - earliest);
    ready[c] = Math.max(0, middle - half);
    due[c] = Math.min(latest, middle + half);
    service[c] = stay;
  }
  return { ready, due, service };
}

const cityName = ({ country, cities }, c) => (country ? country.cities[cities[c].place].name : `City ${c + 1}`);

function clock(scenario, time) {
  const minutes = Math.round((DAY_START + time / speed(scenario)) * 60);
  const hours = Math.floor(minutes / 60), after = `:${String(minutes % 60).padStart(2, "0")}`;
  return daysOf(scenario) > 1 ? `day ${Math.floor(hours / 24) + 1} ${hours % 24}${after}` : hours + after;
}

// a route's customers, without the depot, out of [0, a, b, 0, c, 0]
function routesIn(path) {
  const routes = [];
  let route = [];
  for (const c of path.slice(1)) {
    if (c === 0) { routes.push(route); route = []; } else route.push(c);
  }
  return routes;
}

// when service starts at each customer of a route
function schedule(route, d, n, { ready, service }) {
  let time = 0, from = 0;
  return route.map((c) => {
    const start = Math.max(ready[c], time + d[from * n + c]);
    time = start + service[c];
    from = c;
    return start;
  });
}

// ---------------------------------------------------------------- links

const encode = (value, width) => value.toString(36).padStart(width, "0");
const decode = (text, limit) => {
  const value = /^[0-9a-z]+$/.test(text) ? parseInt(text, 36) : NaN;
  if (!(value >= 0 && value < limit)) throw new Error("This link is damaged.");
  return value;
};

const placeWidth = (country) => (country.cities.length > 36 ? 2 : 1);

// Everything needed to see the same: { scenario, algorithm, opponent, seed } <-> the part of the address after #
function toLink({ scenario, algorithm, opponent, seed }) {
  const { kind, cities, country, file, wind, capacity } = scenario;
  const link = new URLSearchParams({ problem: kind, map: country ? country.id : file ? "file" : "open" });
  const position = (c) => (country ? encode(c.place, placeWidth(country)) : file ? "" : encode(c.x, 2) + encode(c.y, 2));
  link.set("cities", cities.map((c) => position(c) + encode(c.demand, file ? 4 : 1) + encode(c.moment, 1)).join(""));
  if (file) {
    link.set("name", file.name);
    link.set("at", cities.map((c) => `${c.fileX}_${c.fileY}`).join("~"));
  }
  if (KINDS[kind].directed && !country) link.set("wind", wind);
  if (KINDS[kind].routes) link.set("capacity", capacity);
  link.set("algorithm", algorithm);
  if (opponent) link.set("against", opponent);
  if (seed !== undefined) link.set("seed", seed);
  return link.toString();
}

// which of MAPS a link is about, if any
function roadMapIn(text) {
  const map = new URLSearchParams(text).get("map");
  return Object.hasOwn(MAPS, map ?? "") ? map : null;
}

// Throws an Error with a message for people when the link makes no sense: it may have been cut, or tampered with. `country` is the map that the link names (see roadMapIn), or null.
function fromLink(text, country, maxCities) {
  const link = new URLSearchParams(text);
  const fail = () => { throw new Error("This link is damaged."); };
  const kind = link.get("problem"), map = link.get("map"), codes = link.get("cities") ?? "";
  if (!Object.hasOwn(KINDS, kind) || !(country || map === "open" || map === "file")) fail();
  const width = country ? placeWidth(country) + 2 : { open: 6, file: 5 }[map];
  const count = codes.length / width;
  if (!Number.isInteger(count) || count > maxCities) fail();
  const parts = Array.from({ length: count }, (_, i) => codes.slice(i * width, (i + 1) * width));
  const scenario = { kind, country: null, file: null, wind: link.get("wind") ?? "W", capacity: Number(link.get("capacity") ?? 30) };
  if (!Object.hasOwn(WINDS, scenario.wind) || !(Number.isInteger(scenario.capacity) && scenario.capacity > 0 && scenario.capacity < 1e6)) fail();

  const more = (p) => ({ demand: decode(p.slice(0, -1), 36 ** 4), moment: decode(p.slice(-1), 36) });
  if (map === "open") scenario.cities = parts.map((p) => ({ x: decode(p.slice(0, 2), SIZE + 1), y: decode(p.slice(2, 4), SIZE + 1), ...more(p.slice(4)) }));
  if (country) {
    scenario.country = country;
    scenario.cities = parts.map((p) => placeCity(country, decode(p.slice(0, width - 2), country.cities.length), more(p.slice(-2))));
    if (new Set(scenario.cities.map((c) => c.place)).size !== count) fail();
  }
  if (map === "file") {
    const points = (link.get("at") ?? "").split("~").map((p) => p.split("_").map(Number));
    if (points.length !== count || points.some((p) => p.length !== 2 || !p.every(Number.isFinite))) fail();
    Object.assign(scenario, fitFile((link.get("name") ?? "").slice(0, 60), points, parts.map(more)));
  }
  const seed = link.has("seed") ? Number(link.get("seed")) : undefined;
  if (seed !== undefined && !(Number.isInteger(seed) && seed >= 0 && seed < 2 ** 31)) fail();
  return { scenario, algorithm: link.get("algorithm"), opponent: link.get("against"), seed };
}

// ---------------------------------------------------------------- files

// lays out a file's coordinates, whose y points up, on the map
function fitFile(name, points, more) {
  const [xs, ys] = [0, 1].map((axis) => points.map((p) => p[axis]));
  const [minX, maxX, minY, maxY] = [Math.min(...xs), Math.max(...xs), Math.min(...ys), Math.max(...ys)];
  const scale = (SIZE - 2 * MARGIN) / (Math.max(maxX - minX, maxY - minY) || 1); // map units per file unit
  return {
    file: { name, scale, centreX: (minX + maxX) / 2, centreY: (minY + maxY) / 2 },
    cities: points.map(([fileX, fileY], i) => ({
      ...newCity(0, 0), ...more?.[i], fileX, fileY,
      x: SIZE / 2 + (fileX - (minX + maxX) / 2) * scale,
      y: SIZE / 2 - (fileY - (minY + maxY) / 2) * scale,
    })),
  };
}

// Reads the TSPLIB files that have coordinates: { kind, cities, file, capacity }. (The C reader takes many more, but it reads from disk.)
function readFile(text, maxCities) {
  const header = {}, sections = {};
  let section = null;
  for (const line of text.split(/\r?\n/).map((l) => l.trim())) {
    const entry = line.match(/^([A-Z_0-9]+)\s*(?::\s*(.*))?$/i);
    if (!line) continue;
    if (line === "EOF") break;
    if (/^[A-Z_]+_SECTION\s*:?$/.test(line)) sections[section = line.replace(/\s*:?$/, "")] = [];
    else if (/^[-+.\d]/.test(line) && section) sections[section].push(line.split(/\s+/).map(Number));
    else if (entry) { header[entry[1].toUpperCase()] = entry[2] ?? ""; section = null; }
  }
  const { TYPE: type = "", EDGE_WEIGHT_TYPE: weights = "" } = header;
  if (!/^(TSP|CVRP)\b/.test(type)) throw new Error("The demo reads TSPLIB files of type TSP or CVRP.");
  if (weights !== "EUC_2D" || !sections.NODE_COORD_SECTION) throw new Error("The demo only reads files with EUC_2D coordinates. The command line tool reads the others.");
  const rows = sections.NODE_COORD_SECTION, n = Number(header.DIMENSION);
  if (rows.length !== n || n < 3 || rows.some((r, i) => r.length !== 3 || r[0] !== i + 1 || !r.every(Number.isFinite))) throw new Error("The file's coordinates are incomplete.");
  if (n > maxCities) throw new Error(`The file has ${n} cities, and the demo takes at most ${maxCities}.`);

  const isRouting = type.startsWith("CVRP"), capacity = Number(header.CAPACITY);
  let more;
  if (isRouting) {
    const demand = new Map(sections.DEMAND_SECTION);
    more = rows.map(([id]) => ({ demand: demand.get(id) }));
    if (!(Number.isInteger(capacity) && capacity > 0) || more.some(({ demand: q }) => !(Number.isInteger(q) && q >= 0 && q <= capacity))) throw new Error("The file's demands or capacity are not valid.");
    if ((sections.DEPOT_SECTION?.[0]?.[0] ?? 1) !== 1) throw new Error("The demo needs the depot to be the first city.");
  }
  const { cities, file } = fitFile((header.NAME || "file").slice(0, 60), rows.map(([, x, y]) => [x, y]), more);
  return { kind: isRouting ? "cvrp" : "tsp", cities, file, capacity: isRouting ? capacity : undefined };
}

// A file for ./TSP with this problem: { name, text }
function writeFile(scenario) {
  const { kind, cities, country, file, capacity } = scenario, { routes, directed, timed } = KINDS[kind];
  const n = cities.length, d = distances(scenario);
  const base = (file?.name ?? (country ? `${country.id}${n}` : `demo${n}`)).replace(/[^\w.-]/g, "_");
  const rows = (row) => cities.map((c, i) => row(c, i)).join("\n");
  const coordinates = (c) => (file ? [c.fileX, c.fileY] : [c.x, SIZE - c.y]).join(" ");

  if (timed && !country) { // Solomon's format measures time in distance units too
    const w = timeWindows(scenario, d), f = (v) => v.toFixed(4);
    const customers = rows((c, i) => `${i} ${coordinates(c)} ${i ? c.demand : 0} ${f(w.ready[i])} ${f(w.due[i])} ${f(w.service[i])}`);
    return { name: `${base}.txt`, text: `${base}\n\nVEHICLE\nNUMBER CAPACITY\n${n} ${capacity}\n\nCUSTOMER\nCUST NO. XCOORD. YCOORD. DEMAND READY TIME DUE DATE SERVICE TIME\n\n${customers}\n` };
  }
  if (timed) throw new Error("There is no file format for road distances with time windows.");

  const explicit = country || directed;
  const lines = [`NAME : ${base}`, `TYPE : ${routes ? "CVRP" : directed ? "ATSP" : "TSP"}`, `DIMENSION : ${n}`];
  if (country) lines.push(`COMMENT : ${country.attribution}`);
  if (routes) lines.push(`CAPACITY : ${capacity}`);
  lines.push(`EDGE_WEIGHT_TYPE : ${explicit ? "EXPLICIT" : "EUC_2D"}`);
  if (explicit) lines.push("EDGE_WEIGHT_FORMAT : FULL_MATRIX", "EDGE_WEIGHT_SECTION", rows((_, i) => [...d.slice(i * n, (i + 1) * n)].map((v) => Number(v.toFixed(4))).join(" ")));
  else lines.push("NODE_COORD_SECTION", rows((c, i) => `${i + 1} ${coordinates(c)}`));
  if (routes) lines.push("DEMAND_SECTION", rows((c, i) => `${i + 1} ${i ? c.demand : 0}`), "DEPOT_SECTION", "1", "-1");
  return { name: `${base}.${routes ? "vrp" : directed ? "atsp" : "tsp"}`, text: `${lines.join("\n")}\nEOF\n` };
}
