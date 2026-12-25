#!/usr/bin/env python3
"""Generates docs/demo/maps/*.json: outline, cities, road distances and road shapes for the web demo's maps.

Usage: python3 tools/make_demo_maps.py <map>...      (the names are in MAPS below)

Only needed to change the cities; the results are in the repository. Shared links hold city numbers, so new cities go at the end.
(In the maps whose places come from OpenStreetMap, making them again may change the numbers.)
Each map takes from ten to 125 requests to OSRM's public server, a second apart.
A new map also needs a line in MAPS, in docs/demo/problem.js.
Roads: (c) OpenStreetMap contributors (ODbL), routed by OSRM.
Outline: Natural Earth (public domain), or OpenStreetMap.
"""
import itertools
import json
import math
import sys
import time
import urllib.error
import urllib.parse
import urllib.request

OSRM = "https://router.project-osrm.org"
OVERPASS = "https://overpass-api.de/api/interpreter"
OUTLINE = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_{}_admin_0_countries.geojson"
SIZE, MARGIN = 1000, 30  # the demo's map units (see demo.js)

# name, latitude, longitude. The 18 district capitals come first.
PORTUGAL = [
    ("Aveiro", 40.6405, -8.6538), ("Beja", 38.0151, -7.8632), ("Braga", 41.5454, -8.4265), ("Bragança", 41.8061, -6.7567),
    ("Castelo Branco", 39.8222, -7.4909), ("Coimbra", 40.2033, -8.4103), ("Évora", 38.5714, -7.9135), ("Faro", 37.0194, -7.9304),
    ("Guarda", 40.5373, -7.2658), ("Leiria", 39.7436, -8.8071), ("Lisboa", 38.7223, -9.1393), ("Portalegre", 39.2967, -7.4285),
    ("Porto", 41.1579, -8.6291), ("Santarém", 39.2362, -8.6859), ("Setúbal", 38.5244, -8.8882), ("Viana do Castelo", 41.6932, -8.8329),
    ("Vila Real", 41.3010, -7.7422), ("Viseu", 40.6566, -7.9125),
    ("Chaves", 41.7400, -7.4710), ("Covilhã", 40.2806, -7.5049), ("Elvas", 38.8810, -7.1630), ("Figueira da Foz", 40.1508, -8.8618),
    ("Lagos", 37.1028, -8.6730), ("Mirandela", 41.4870, -7.1870), ("Moura", 38.1400, -7.4500), ("Peniche", 39.3558, -9.3811),
    ("Sines", 37.9560, -8.8690), ("Tavira", 37.1270, -7.6500), ("Tomar", 39.6036, -8.4150), ("Vilar Formoso", 40.6130, -6.8350),
]


# The first 15 are the largest. In deliveries, the first city chosen is the depot: hence Madrid.
IBERIA = [
    ("Madrid", 40.4168, -3.7038), ("Barcelona", 41.3874, 2.1686), ("Lisboa", 38.7223, -9.1393), ("Porto", 41.1579, -8.6291),
    ("València", 39.4699, -0.3763), ("Sevilla", 37.3891, -5.9845), ("Zaragoza", 41.6488, -0.8891), ("Málaga", 36.7213, -4.4214),
    ("Murcia", 37.9922, -1.1307), ("Bilbao", 43.2630, -2.9350), ("Alacant", 38.3452, -0.4810), ("Córdoba", 37.8882, -4.7794),
    ("Valladolid", 41.6523, -4.7245), ("Vigo", 42.2406, -8.7207), ("Gijón", 43.5322, -5.6611),
    ("A Coruña", 43.3623, -8.4115), ("Granada", 37.1773, -3.5986), ("Badajoz", 38.8794, -6.9707), ("Salamanca", 40.9701, -5.6635),
    ("Burgos", 42.3439, -3.6969), ("León", 42.5987, -5.5671), ("Pamplona", 42.8125, -1.6458), ("Santander", 43.4623, -3.8100),
    ("Cádiz", 36.5271, -6.2886), ("Almería", 36.8340, -2.4637), ("Albacete", 38.9943, -1.8585), ("Coimbra", 40.2033, -8.4103),
    ("Faro", 37.0194, -7.9304), ("Lleida", 41.6176, 0.6200), ("Bragança", 41.8061, -6.7567),
]
# The first 13 are the regional capitals (those of the mainland).
FRANCE = [
    ("Paris", 48.8566, 2.3522), ("Lyon", 45.7640, 4.8357), ("Marseille", 43.2965, 5.3698), ("Toulouse", 43.6047, 1.4442),
    ("Bordeaux", 44.8378, -0.5792), ("Lille", 50.6292, 3.0573), ("Nantes", 47.2184, -1.5536), ("Strasbourg", 48.5734, 7.7521),
    ("Rennes", 48.1173, -1.6778), ("Rouen", 49.4432, 1.0999), ("Dijon", 47.3220, 5.0415), ("Orléans", 47.9030, 1.9093),
    ("Nice", 43.7102, 7.2620), ("Montpellier", 43.6108, 3.8767), ("Grenoble", 45.1885, 5.7245), ("Clermont-Ferrand", 45.7772, 3.0870),
    ("Limoges", 45.8336, 1.2611), ("Brest", 48.3904, -4.4861), ("Reims", 49.2583, 4.0317), ("Metz", 49.1193, 6.1757),
    ("Tours", 47.3941, 0.6848), ("Le Mans", 48.0061, 0.1996), ("Caen", 49.1829, -0.3707), ("Perpignan", 42.6887, 2.8948),
    ("Bayonne", 43.4929, -1.4748), ("Besançon", 47.2378, 6.0241), ("La Rochelle", 46.1603, -1.1511), ("Poitiers", 46.5802, 0.3404),
    ("Calais", 50.9513, 1.8587), ("Troyes", 48.2973, 4.0744),
]
# The first 19 are the regional capitals (all but Cagliari).
ITALY = [
    ("Roma", 41.9028, 12.4964), ("Milano", 45.4642, 9.1900), ("Napoli", 40.8518, 14.2681), ("Torino", 45.0703, 7.6869),
    ("Palermo", 38.1157, 13.3615), ("Genova", 44.4056, 8.9463), ("Bologna", 44.4949, 11.3426), ("Firenze", 43.7696, 11.2558),
    ("Bari", 41.1171, 16.8719), ("Venezia", 45.4384, 12.3200), ("Trieste", 45.6495, 13.7768), ("Perugia", 43.1107, 12.3908),
    ("Ancona", 43.6158, 13.5189), ("L'Aquila", 42.3498, 13.3995), ("Campobasso", 41.5603, 14.6627), ("Potenza", 40.6395, 15.8051),
    ("Catanzaro", 38.9098, 16.5877), ("Trento", 46.0748, 11.1217), ("Aosta", 45.7370, 7.3201),
    ("Catania", 37.5079, 15.0830), ("Verona", 45.4384, 10.9916), ("Messina", 38.1938, 15.5540), ("Taranto", 40.4644, 17.2470),
    ("Lecce", 40.3515, 18.1750), ("Foggia", 41.4622, 15.5446), ("Pescara", 42.4618, 14.2161), ("Pisa", 43.7228, 10.4017),
    ("Reggio Calabria", 38.1113, 15.6473), ("Siracusa", 37.0755, 15.2866), ("Bolzano", 46.4983, 11.3548),
]
# The first 25 are the capitals of the European Union (all but Nicosia and Valletta).
EUROPE = [
    ("Brussels", 50.8503, 4.3517), ("Paris", 48.8566, 2.3522), ("Berlin", 52.5200, 13.4050), ("Madrid", 40.4168, -3.7038),
    ("Rome", 41.9028, 12.4964), ("Lisbon", 38.7223, -9.1393), ("Vienna", 48.2082, 16.3738), ("Warsaw", 52.2297, 21.0122),
    ("Prague", 50.0755, 14.4378), ("Budapest", 47.4979, 19.0402), ("Bucharest", 44.4268, 26.1025), ("Sofia", 42.6977, 23.3219),
    ("Athens", 37.9838, 23.7275), ("Copenhagen", 55.6761, 12.5683), ("Stockholm", 59.3293, 18.0686), ("Helsinki", 60.1699, 24.9384),
    ("Tallinn", 59.4370, 24.7536), ("Riga", 56.9496, 24.1052), ("Vilnius", 54.6872, 25.2797), ("Dublin", 53.3498, -6.2603),
    ("Amsterdam", 52.3676, 4.9041), ("Luxembourg", 49.6116, 6.1319), ("Ljubljana", 46.0569, 14.5058), ("Zagreb", 45.8150, 15.9819),
    ("Bratislava", 48.1486, 17.1077),
    ("London", 51.5074, -0.1278), ("Oslo", 59.9139, 10.7522), ("Bern", 46.9480, 7.4474), ("Belgrade", 44.7866, 20.4489),
    ("Sarajevo", 43.8563, 18.4131),
    # and seventy more, spread over the map
    ("Porto", 41.150, -8.611), ("Seville", 37.389, -5.984), ("Valencia", 39.470, -0.376), ("Barcelona", 41.387, 2.170), ("Bilbao", 43.263, -2.935),
    ("Bordeaux", 44.838, -0.579), ("Nantes", 47.218, -1.554), ("Lyon", 45.764, 4.836), ("Marseille", 43.296, 5.370), ("Manchester", 53.480, -2.242),
    ("Edinburgh", 55.953, -3.188), ("Belfast", 54.597, -5.930), ("Frankfurt", 50.110, 8.682), ("Hamburg", 53.551, 9.994), ("Munich", 48.137, 11.576),
    ("Milan", 45.464, 9.190), ("Naples", 40.852, 14.268), ("Palermo", 38.116, 13.361), ("Krakow", 50.062, 19.937), ("Gdansk", 54.352, 18.647),
    ("Gothenburg", 57.709, 11.975), ("Bergen", 60.393, 5.324), ("Trondheim", 63.430, 10.395), ("Umea", 63.826, 20.263), ("Podgorica", 42.441, 19.263),
    ("Tirana", 41.328, 19.818), ("Skopje", 41.998, 21.435), ("Thessaloniki", 40.640, 22.944), ("Cluj-Napoca", 46.770, 23.591), ("Chisinau", 47.011, 28.864),
    ("Zurich", 47.377, 8.541), ("Turin", 45.070, 7.687), ("Venice", 45.490, 12.242), ("Florence", 43.770, 11.256), ("Bari", 41.117, 16.872),
    ("Catania", 37.508, 15.083), ("Nice", 43.710, 7.262), ("Toulouse", 43.605, 1.444), ("Lille", 50.629, 3.057), ("Strasbourg", 48.573, 7.752),
    ("Brest", 48.390, -4.486), ("Zaragoza", 41.649, -0.889), ("Malaga", 36.721, -4.421), ("A Coruna", 43.362, -8.412), ("Cologne", 50.938, 6.960),
    ("Stuttgart", 48.776, 9.183), ("Leipzig", 51.340, 12.375), ("Hanover", 52.376, 9.732), ("Graz", 47.071, 15.439), ("Birmingham", 52.486, -1.890),
    ("Glasgow", 55.864, -4.252), ("Cardiff", 51.482, -3.179), ("Plymouth", 50.375, -4.143), ("Inverness", 57.478, -4.225), ("Cork", 51.898, -8.476),
    ("Galway", 53.271, -9.057), ("Aarhus", 56.163, 10.204), ("Stavanger", 58.970, 5.733), ("Sundsvall", 62.391, 17.307), ("Lulea", 65.585, 22.157),
    ("Oulu", 65.012, 25.465), ("Tampere", 61.498, 23.761), ("Wroclaw", 51.108, 17.038), ("Poznan", 52.406, 16.925), ("Kosice", 48.716, 21.261),
    ("Timisoara", 45.749, 21.209), ("Constanta", 44.173, 28.638), ("Varna", 43.214, 27.915), ("Split", 43.508, 16.440), ("Istanbul", 41.008, 28.978),
]

# countries: whose outline to draw and to fit in the map (their islands far from the cities are left out); None: all that is around the cities
# legs: how many roads to ask for at a time (long ones make long answers)
# show: more points that have to fit in the frame (between Stockholm and Helsinki, the road goes around the Gulf of Bothnia)
# area: instead of cities and countries, a Portuguese administrative area of OpenStreetMap, by level and name; how many places it
#       should have, which kinds of place always go in, and which fill what is left
MAPS = {
    "portugal": {"cities": PORTUGAL, "countries": ["PRT"], "legs": 60},
    "iberia": {"cities": IBERIA, "countries": ["PRT", "ESP"], "legs": 40},
    "france": {"cities": FRANCE, "countries": ["FRA"], "legs": 40},
    "italy": {"cities": ITALY, "countries": ["ITA"], "legs": 40},
    "europe": {"cities": EUROPE, "countries": None, "legs": 40, "show": [(24.1, 66.0)]},
    "aveiro": {"area": (6, "Aveiro"), "places": 100, "always": ["city", "town"], "fill": ["village"], "legs": 60},
    "oliveira-do-bairro": {"area": (7, "Oliveira do Bairro"), "places": 100, "always": ["city", "town"],
                           "fill": ["village", "hamlet", "neighbourhood", "locality"], "legs": 60},
}


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "tsp-demo-map-generator"})
    try:
        with urllib.request.urlopen(request, timeout=90) as response:
            return json.load(response)
    except urllib.error.HTTPError as error:
        sys.exit(f"{url[:120]}...: HTTP {error.code}: {error.read()[:300]}")


def osrm(service, cities, stops, options):
    time.sleep(1.1)
    coordinates = ";".join(f"{cities[c][2]},{cities[c][1]}" for c in stops)
    answer = fetch(f"{OSRM}/{service}/v1/driving/{coordinates}?{options}")
    if answer["code"] != "Ok":
        raise SystemExit(f"OSRM: {answer}")
    return answer


def drive(cities, stops):
    """The points of the road from each stop to the next. The answer is one line for the whole trip, cut here at the stops:
    much smaller than a line for each leg, which only comes with every driving instruction."""
    answer = osrm("route", cities, stops, "overview=full&geometries=polyline&continue_straight=false")
    line, legs = decode(answer["routes"][0]["geometry"]), answer["routes"][0]["legs"]
    cuts = [0]
    for stop in answer["waypoints"][1:]:
        lon, lat = stop["location"]
        cuts.append(next(i for i in range(cuts[-1], len(line)) if abs(line[i][0] - lon) + abs(line[i][1] - lat) < 2.5e-5))
    parts = [line[a : b + 1] for a, b in zip(cuts, cuts[1:])]
    for part, leg in zip(parts, legs):  # a stop found too soon, on a road that passes it twice, would show up here
        length = sum(math.hypot((bx - ax) * math.cos(math.radians(ay)), by - ay) for (ax, ay), (bx, by) in zip(part, part[1:])) * 111195
        assert abs(length - leg["distance"]) < 0.01 * leg["distance"] + 100, (length, leg["distance"])
    return parts


def decode(text):
    """Google's polyline: the differences between points, in 1e-5 degrees and latitude first. Returns (longitude, latitude) pairs."""
    values, value, shift = [], 0, 0
    for c in text:
        bits = ord(c) - 63
        value |= (bits & 31) << shift
        shift += 5
        if bits < 32:
            values.append(~(value >> 1) if value & 1 else value >> 1)
            value = shift = 0
    latitudes, longitudes = itertools.accumulate(values[::2]), itertools.accumulate(values[1::2])
    return [(lon / 1e5, lat / 1e5) for lat, lon in zip(latitudes, longitudes)]


def walk_over_all_pairs(n):
    """A walk that drives between every two cities at least once (Hierholzer), so that few long requests cover all pairs."""
    left = {v: set(range(n)) - {v} for v in range(n)}
    if n % 2 == 0:  # leave out a perfect matching, to make every degree even; its pairs are added at the end
        for v in range(0, n, 2):
            left[v].discard(v + 1)
            left[v + 1].discard(v)
    stack, walk = [0], []
    while stack:
        v = stack[-1]
        if left[v]:
            u = min(left[v])
            left[v].discard(u)
            left[u].discard(v)
            stack.append(u)
        else:
            walk.append(stack.pop())
    return walk + (list(range(1, n)) if n % 2 == 0 else [])  # the walk ends where it began, at 0


def thin(points):
    """Leaves out points too close to the one before to be seen, which are most of them on a long road: simplify is slow"""
    kept = points[:1]
    for p in points[1:-1]:
        if math.hypot(p[0] - kept[-1][0], p[1] - kept[-1][1]) > 0.2:
            kept.append(p)
    return kept + points[-1:]


def simplify(points, tolerance):
    """Douglas-Peucker"""
    if len(points) < 3:
        return points
    (ax, ay), (bx, by) = points[0], points[-1]
    length = math.hypot(bx - ax, by - ay)

    def distance(p):
        if length == 0:
            return math.hypot(p[0] - ax, p[1] - ay)
        t = max(0, min(1, ((p[0] - ax) * (bx - ax) + (p[1] - ay) * (by - ay)) / length**2))
        return math.hypot(p[0] - ax - t * (bx - ax), p[1] - ay - t * (by - ay))

    worst = max(range(1, len(points) - 1), key=lambda i: distance(points[i]))
    if distance(points[worst]) <= tolerance:
        return [points[0], points[-1]]
    return simplify(points[: worst + 1], tolerance)[:-1] + simplify(points[worst:], tolerance)


def azimuthal(lon0, lat0):
    """Lambert's equal-area projection around a point: (lon, lat) -> (x, y), in Earth radii, with y pointing down"""
    sin0, cos0 = math.sin(math.radians(lat0)), math.cos(math.radians(lat0))

    def project(lon, lat):
        l, p = math.radians(lon - lon0), math.radians(lat)
        k = math.sqrt(2 / max(1e-9, 1 + sin0 * math.sin(p) + cos0 * math.cos(p) * math.cos(l)))
        return k * math.cos(p) * math.sin(l), -k * (cos0 * math.sin(p) - sin0 * math.cos(p) * math.cos(l))

    return project


def rings(relation):
    """The closed outlines of a boundary relation, whose ways come in any order and direction"""
    ways = [[(p["lon"], p["lat"]) for p in m["geometry"]] for m in relation["members"] if m["type"] == "way" and m["role"] == "outer"]
    while ways:
        ring = ways.pop()
        while ring[0] != ring[-1]:
            following = next(w for w in ways if ring[-1] in (w[0], w[-1]))
            ways.remove(following)
            ring += following[1:] if following[0] == ring[-1] else following[-2::-1]
        yield ring


def read_area(level, name, places, always, fill):
    """Cities and polygons of an administrative area, from OpenStreetMap"""
    kinds = "|".join(always + fill)
    query = f"""[out:json][timeout:60]; area["ISO3166-1"="PT"][admin_level=2]->.pt;
        rel(area.pt)[boundary=administrative][admin_level={level}][name="{name}"]; map_to_area->.a;
        (node[place~"^({kinds})$"][name](area.a); rel(area.a)[boundary=administrative][admin_level={level + 1}];); out geom;"""
    found = fetch(f"{OVERPASS}?{urllib.parse.urlencode({'data': query})}")["elements"]
    parts = [e for e in found if e["type"] == "relation"]
    nodes = sorted((e for e in found if e["type"] == "node"), key=lambda e: e["id"])
    shrink = math.cos(math.radians(nodes[0]["lat"]))

    def distance(a, b):  # in kilometres, near enough
        return 111.2 * math.hypot((a["lon"] - b["lon"]) * shrink, a["lat"] - b["lat"])

    # first the area's own town, then those that name its parts, then the other towns
    names = [part["tags"]["name"] for part in parts]
    nodes.sort(key=lambda e: (e["tags"]["name"] != name, e["tags"]["name"] not in names, always.index(e["tags"]["place"]) if e["tags"]["place"] in always else 9))
    chosen, rest = [], []
    for e in nodes:
        (chosen if e["tags"]["place"] in always else rest).append(e)
    # and then, each time, the place that is furthest from all those chosen
    while rest and len(chosen) < places:
        best = max(rest, key=lambda e: min(distance(e, c) for c in chosen))
        rest.remove(best)
        if all(e["tags"]["name"] != best["tags"]["name"] for e in chosen) and min(distance(best, c) for c in chosen) > 0.25:
            chosen.append(best)
    return [(e["tags"]["name"], e["lat"], e["lon"]) for e in chosen[:places]], [ring for part in parts for ring in rings(part)]


def equirectangular(lon0, lat0):
    shrink = math.cos(math.radians(lat0))
    return lambda lon, lat: (lon * shrink, -lat)


def clip(points, low, high):
    """The part of a polygon inside the square from low to high (Sutherland-Hodgman)"""
    for axis, limit, sign in ((0, low, 1), (0, high, -1), (1, low, 1), (1, high, -1)):
        inside = lambda p: sign * (p[axis] - limit) >= 0
        kept = []
        for a, b in zip(points[-1:] + points[:-1], points):
            if inside(a) != inside(b):
                t = (limit - a[axis]) / (b[axis] - a[axis])
                kept.append((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
            if inside(b):
                kept.append(b)
        points = kept
    return points


def area(points):
    return abs(sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1]))) / 2


def country_polygons(countries, box):
    polygons = []
    for feature in fetch(OUTLINE.format("10m" if countries else "50m"))["features"]:
        if countries and feature["properties"]["ADM0_A3"] not in countries:
            continue
        geometry = feature["geometry"]
        for polygon in geometry["coordinates"] if geometry["type"] == "MultiPolygon" else [geometry["coordinates"]]:
            if any(box[0] <= p[0] <= box[2] and box[1] <= p[1] <= box[3] for p in polygon[0]):
                polygons.append([tuple(p[:2]) for p in polygon[0]])
    return polygons


def polyline(points):
    """Whole numbers as text: differences between successive points, in base 32 digits from '?' on, as in Google's encoded polylines"""
    text, previous = [], (0, 0)
    for point in points:
        for value, before in zip(point, previous):
            rest = (value - before) << 1 if value >= before else ~((value - before) << 1)
            while rest >= 32:
                text.append(chr((rest & 31 | 32) + 63))
                rest >>= 5
            text.append(chr(rest + 63))
        previous = point
    return "".join(text)


def make_map(name):
    options = MAPS[name]
    legs, is_local = options["legs"], "area" in options
    if is_local:
        cities, polygons = read_area(*options["area"], options["places"], options["always"], options["fill"])
        countries = True
    else:
        cities, countries = options["cities"], options["countries"]
    shown = [(c[2], c[1]) for c in cities] + options.get("show", [])
    longitudes, latitudes = zip(*shown)
    box = min(longitudes) - 1.5, min(latitudes) - 1.5, max(longitudes) + 1.5, max(latitudes) + 1.5
    if not is_local:
        polygons = country_polygons(countries, box)

    # Portugal keeps the projection it was first published with
    projection = (equirectangular if name == "portugal" else azimuthal)((box[0] + box[2]) / 2, 39.5 if name == "portugal" else (box[1] + box[3]) / 2)
    fitted = [projection(*p) for polygon in polygons for p in polygon] if countries else [projection(*p) for p in shown]
    (min_x, max_x), (min_y, max_y) = [(min(p[axis] for p in fitted), max(p[axis] for p in fitted)) for axis in (0, 1)]
    margin = MARGIN if countries else 2 * MARGIN
    scale = (SIZE - 2 * margin) / max(max_x - min_x, max_y - min_y)

    def project(lon, lat):
        x, y = projection(lon, lat)
        return SIZE / 2 + (x - (min_x + max_x) / 2) * scale, SIZE / 2 + (y - (min_y + max_y) / 2) * scale

    def flat(points):
        return [round(value) for point in points for value in point]

    outlines = [clip([project(*p) for p in polygon], 0, SIZE) for polygon in polygons]
    outlines = [flat(simplify(o + o[:1], 0.7)) for o in outlines if len(o) > 2 and area(o) > 12]

    n = len(cities)
    metres = osrm("table", cities, range(n), "annotations=distance")["distances"]

    roads = {}  # (a, b) with a < b: the road between them, driven one way
    walk = walk_over_all_pairs(n)
    for first in range(0, len(walk) - 1, legs):
        stops = walk[first : first + legs + 1]
        for points, a, b in zip(drive(cities, stops), stops, stops[1:]):
            if (min(a, b), max(a, b)) in roads:
                continue
            points = thin([project(*p) for p in points])
            roads[min(a, b), max(a, b)] = polyline([(round(x), round(y)) for x, y in simplify(points if a < b else points[::-1], 1.0)])
    assert len(roads) == n * (n - 1) // 2

    places = [(city, *project(lon, lat)) for city, lat, lon in cities]
    return {
        "attribution": "Roads, places and limits © OpenStreetMap contributors, routed by OSRM." if is_local
        else "Roads © OpenStreetMap contributors, routed by OSRM. Outline: Natural Earth.",
        "outlines": outlines,
        "cities": [{"name": city, "x": round(x, 1), "y": round(y, 1)} for city, x, y in places],
        "km": [[round(d / 1000, 2 if is_local else 1) for d in row] for row in metres],  # km[a][b]: from a to b, which may differ from km[b][a]
        "roads": [roads[pair] for pair in sorted(roads)],  # 0-1, 0-2, ..., 1-2, ...
    }


def main():
    if len(sys.argv) < 2 or any(name not in MAPS for name in sys.argv[1:]):
        sys.exit(f"usage: make_demo_maps.py MAP...   maps: {', '.join(MAPS)}")
    sys.setrecursionlimit(10000)
    for name in sys.argv[1:]:
        data = make_map(name)
        with open(f"docs/demo/maps/{name}.json", "w", encoding="utf-8") as f:
            json.dump(data, f, ensure_ascii=False, separators=(",", ":"))
            f.write("\n")
        print(name, "done", flush=True)


if __name__ == "__main__":
    main()
