#!/usr/bin/env python3
"""Generates docs/demo/portugal.json: outline, cities, road distances and road shapes for the web demo's map of Portugal.

Usage: python3 tools/make_portugal_map.py [docs/demo/portugal.json]

Only needed to change the cities; the result is in the repository. 
It takes about ten requests to OSRM's public server, a second apart.
Roads: (c) OpenStreetMap contributors (ODbL), routed by OSRM. 
Outline: Natural Earth (public domain).
"""
import json
import math
import sys
import time
import urllib.request

OSRM = "https://router.project-osrm.org"
OUTLINE = "https://raw.githubusercontent.com/nvkelso/natural-earth-vector/master/geojson/ne_10m_admin_0_countries.geojson"
SIZE, MARGIN = 1000, 30  # the demo's map units (see demo.js)

# name, latitude, longitude. The 18 district capitals come first.
CITIES = [
    ("Aveiro", 40.6405, -8.6538), ("Beja", 38.0151, -7.8632), ("Braga", 41.5454, -8.4265), ("Bragança", 41.8061, -6.7567),
    ("Castelo Branco", 39.8222, -7.4909), ("Coimbra", 40.2033, -8.4103), ("Évora", 38.5714, -7.9135), ("Faro", 37.0194, -7.9304),
    ("Guarda", 40.5373, -7.2658), ("Leiria", 39.7436, -8.8071), ("Lisboa", 38.7223, -9.1393), ("Portalegre", 39.2967, -7.4285),
    ("Porto", 41.1579, -8.6291), ("Santarém", 39.2362, -8.6859), ("Setúbal", 38.5244, -8.8882), ("Viana do Castelo", 41.6932, -8.8329),
    ("Vila Real", 41.3010, -7.7422), ("Viseu", 40.6566, -7.9125),
    ("Chaves", 41.7400, -7.4710), ("Covilhã", 40.2806, -7.5049), ("Elvas", 38.8810, -7.1630), ("Figueira da Foz", 40.1508, -8.8618),
    ("Lagos", 37.1028, -8.6730), ("Mirandela", 41.4870, -7.1870), ("Moura", 38.1400, -7.4500), ("Peniche", 39.3558, -9.3811),
    ("Sines", 37.9560, -8.8690), ("Tavira", 37.1270, -7.6500), ("Tomar", 39.6036, -8.4150), ("Vilar Formoso", 40.6130, -6.8350),
]


def fetch(url):
    request = urllib.request.Request(url, headers={"User-Agent": "tsp-demo-map-generator"})
    with urllib.request.urlopen(request, timeout=90) as response:
        return json.load(response)


def osrm(service, stops, options):
    time.sleep(1.1)
    coordinates = ";".join(f"{CITIES[c][2]},{CITIES[c][1]}" for c in stops)
    answer = fetch(f"{OSRM}/{service}/v1/driving/{coordinates}?{options}")
    if answer["code"] != "Ok":
        raise SystemExit(f"OSRM: {answer}")
    return answer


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


def main():
    output = sys.argv[1] if len(sys.argv) > 1 else "docs/demo/portugal.json"
    sys.setrecursionlimit(10000)

    # mainland: the largest polygon
    countries = fetch(OUTLINE)["features"]
    portugal = next(f for f in countries if f["properties"]["ADM0_A3"] == "PRT")["geometry"]["coordinates"]
    outline = max((polygon[0] for polygon in portugal), key=len)

    # equirectangular projection around the middle of the country, fitted to the map's height
    shrink = math.cos(math.radians(39.5))
    xs, ys = [p[0] * shrink for p in outline], [-p[1] for p in outline]
    scale = (SIZE - 2 * MARGIN) / (max(ys) - min(ys))
    middle = (min(xs) + max(xs)) / 2

    def project(lon, lat):
        return SIZE / 2 + (lon * shrink - middle) * scale, MARGIN + (-lat - min(ys)) * scale

    def flat(points):
        return [round(value) for point in points for value in point]

    n = len(CITIES)
    metres = osrm("table", range(n), "annotations=distance")["distances"]

    roads = {}  # "a,b" with a < b: the road between them, driven one way
    walk = walk_over_all_pairs(n)
    for first in range(0, len(walk) - 1, 60):
        stops = walk[first : first + 61]
        for leg, a, b in zip(osrm("route", stops, "steps=true&geometries=geojson&overview=false")["routes"][0]["legs"], stops, stops[1:]):
            if f"{min(a, b)},{max(a, b)}" in roads:
                continue
            points = [project(*p) for step in leg["steps"] for p in step["geometry"]["coordinates"]]
            roads[f"{min(a, b)},{max(a, b)}"] = flat(simplify(points if a < b else points[::-1], 1.0))
    assert len(roads) == n * (n - 1) // 2

    data = {
        "attribution": "Roads © OpenStreetMap contributors, routed by OSRM. Outline: Natural Earth.",
        "outline": flat(simplify([project(*p) for p in outline], 0.7)),
        "cities": [{"name": name, "x": round(project(lon, lat)[0], 1), "y": round(project(lon, lat)[1], 1)} for name, lat, lon in CITIES],
        "km": [[round(d / 1000, 1) for d in row] for row in metres],  # km[a][b]: from a to b, which may differ from km[b][a]
        "roads": roads,
    }
    with open(output, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, separators=(",", ":"))
        f.write("\n")


if __name__ == "__main__":
    main()