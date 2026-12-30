"""Road model: widths, lanes, speeds, surface polygons, Danish markings, navigation graph."""
import math
import numpy as np, shapely
from shapely.geometry import LineString, Point
from shapely.ops import unary_union, substring
from shapely import STRtree
from .features import lines

# class: (total width two-way m, default rural km/h, default urban km/h, drivable by car)
CLASSES = {
    "motorway": (11.5, 130, 110, 1), "motorway_link": (6, 80, 80, 1), "trunk": (8.5, 80, 70, 1), "trunk_link": (6, 70, 50, 1),
    "primary": (8, 80, 50, 1), "primary_link": (5.5, 60, 50, 1), "secondary": (7.5, 80, 50, 1), "secondary_link": (5.5, 60, 50, 1),
    "tertiary": (6.5, 80, 50, 1), "tertiary_link": (5, 60, 50, 1), "unclassified": (5.5, 80, 50, 1), "residential": (6, 50, 50, 1),
    "living_street": (5, 15, 15, 1), "service": (3.8, 30, 20, 1), "track": (3, 30, 30, 1), "busway": (6.5, 50, 50, 0),
    "pedestrian": (5, 10, 10, 0), "cycleway": (2.4, 0, 0, 0), "footway": (1.7, 0, 0, 0), "path": (1.4, 0, 0, 0),
    "steps": (2, 0, 0, 0), "bridleway": (2, 0, 0, 0), "raceway": (7, 0, 0, 0)}
LOOSE = {"gravel", "fine_gravel", "compacted", "dirt", "ground", "unpaved", "grass", "sand", "pebblestone", "earth", "mud"}
MAJOR = {"motorway", "trunk", "primary", "secondary", "tertiary"}
# surface layers, highest priority first when overlapping
ASPHALT, SERVICE, CYCLE, SIDEWALK, GRAVEL, PEDESTRIAN, BALLAST, PLATFORM, DRIVEWAY = range(9)


def num(s, d=None):
    try: return float(str(s).replace(",", ".").split(";")[0].split()[0])
    except (ValueError, IndexError): return d


def width(t):
    w, *_ = CLASSES[t["highway"]]
    if num(t.get("width")): return min(30, max(1, num(t["width"])))
    n = num(t.get("lanes"))
    if t.get("oneway") == "yes" and t["highway"] not in ("cycleway", "footway", "path", "service"):
        return max(4.2, (n or (2 if t["highway"] == "motorway" else 1)) * 3.4 + 1)
    if n and n >= 2 and t["highway"] not in ("residential", "service"): return max(w, n * 3.25 + .8)
    if t.get("service") in ("driveway", "parking_aisle", "alley"): return 5.5 if t["service"] == "parking_aisle" else 3.2
    return w


def is_road(f):
    return f.kind == "line" and f.t.get("highway") in CLASSES and f.t.get("tunnel") not in ("yes", "building_passage") \
        and f.t.get("indoor") != "yes" and f.g.length > .5


def layer_of(t):
    h = t["highway"]; loose = t.get("surface") in LOOSE
    if h in ("cycleway",): return GRAVEL if loose else CYCLE
    if h in ("footway", "path", "bridleway", "steps", "pedestrian"):
        if h in ("path", "bridleway") and "surface" not in t: loose = True
        return GRAVEL if loose else (PEDESTRIAN if h in ("pedestrian", "steps") else SIDEWALK)
    if h == "track": return GRAVEL if t.get("surface") != "asphalt" else SERVICE
    if loose: return GRAVEL
    return SERVICE if h == "service" else ASPHALT


def speed(t, urban):
    v = num(t.get("maxspeed"))
    if v: return v
    m = {"DK:urban": 50, "DK:rural": 80, "DK:motorway": 130}.get(t.get("maxspeed", ""))
    return m or CLASSES[t["highway"]][2 if urban else 1]


def quad(a, b, w):
    dx, dy = b[0] - a[0], b[1] - a[1]; n = math.hypot(dx, dy) or 1
    ox, oy = -dy / n * w / 2, dx / n * w / 2
    return (a[0] + ox, a[1] + oy, b[0] + ox, b[1] + oy, b[0] - ox, b[1] - oy, a[0] - ox, a[1] - oy)


def markings(roads, urban_of, node_use, points):
    """White Danish road markings as ground quads: centre/lane/edge lines, zebra, yield teeth, stop lines."""
    car = [r for r in roads if CLASSES[r.t["highway"]][3]]
    tree = STRtree([r.g for r in car]); out = []
    node_xy = {}
    for r in car:
        for n, c in zip(r.nodes or [], r.g.coords): node_xy[n] = c[:2]
    junction = {n for n, u in node_use.items() if u >= 3}

    def dashed(l, on, off, w):
        s = off / 2
        while s < l.length - .5:
            e = min(l.length, s + on)
            a, m, b = (l.interpolate(v) for v in (s, (s + e) / 2, e))
            out.append(quad(a.coords[0], m.coords[0], w)); out.append(quad(m.coords[0], b.coords[0], w))
            s += on + off

    def solid(l, w):
        c = np.asarray(l.segmentize(6).coords)
        out.extend(quad(p, q, w) for p, q in zip(c[:-1], c[1:]))

    for r in car:
        h = r.t["highway"].replace("_link", "")
        if h not in MAJOR and (h != "unclassified" or not num(r.t.get("lanes"), 0) >= 2) or layer_of(r.t) == GRAVEL or h in ("service", "track", "living_street"): continue
        w = width(r.t); urban = urban_of(r); one = r.t.get("oneway") == "yes" or r.t.get("junction") == "roundabout"
        cuts = []
        for n in r.nodes or []:
            if n in junction and n in node_xy:
                ws = [width(car[i].t) for i in tree.query(Point(node_xy[n]).buffer(.5), "intersects")
                      if n in (car[i].nodes or []) and car[i].id != r.id and car[i].t["highway"] not in ("service", "track")]
                if ws: cuts.append(Point(node_xy[n]).buffer(max(ws) / 2 + 2.5))
        cut = unary_union(cuts) if cuts else None
        n_l = int(num(r.t.get("lanes"), 0) or (2 if not one else 1))
        lane = (w - .8) / max(1, n_l)

        def put(off, fn):
            l = r.g if abs(off) < .05 else r.g.offset_curve(off)
            for p in lines(l.difference(cut) if cut is not None else l):
                if p.length > 2: fn(p)
        for k in range(1, n_l):
            put((k - n_l / 2) * lane, (lambda l: dashed(l, 5, 5, .12)) if urban else (lambda l: dashed(l, 5, 10, .12)))
        if not urban and h != "residential":
            for s in (-1, 1): put(s * (w / 2 - .3), lambda l: solid(l, .15 if h != "motorway" else .3))

    for p in points:
        hw = p.t.get("highway")
        if hw not in ("crossing", "give_way", "stop", "traffic_signals"): continue
        if hw == "crossing" and p.t.get("crossing") in ("unmarked", "informal", None) and p.t.get("crossing:markings") in (None, "no"): continue
        i = [j for j in tree.query(p.g.buffer(.6), "intersects") if p.id in (car[j].nodes or [])]
        if not i: continue
        r = car[i[0]]; s = r.g.project(p.g); a, b = r.g.interpolate(max(0, s - .6)), r.g.interpolate(min(r.g.length, s + .6))
        L = math.hypot(b.x - a.x, b.y - a.y) or 1; ux, uy = (b.x - a.x) / L, (b.y - a.y) / L; vx, vy = -uy, ux
        w = width(r.t); x, y = p.g.x, p.g.y
        if hw == "crossing":  # zebra: 0.5 m bars, 3 m long
            k = int((w - .3) / 1.0)
            for j in range(k):
                o = (j - (k - 1) / 2) * 1.0
                out.append(quad((x + vx * o - ux * 1.5, y + vy * o - uy * 1.5), (x + vx * o + ux * 1.5, y + vy * o + uy * 1.5), .5))
        else:
            back = r.t.get("oneway") != "yes" and (p.t.get("direction") == "backward" or (p.t.get("direction") is None and s < r.g.length / 2))
            if hw == "traffic_signals" and any(q >= 3 for q in [node_use.get(p.id, 0)]): continue  # signal mapped on the junction itself
            d = -1 if back else 1; ux, uy, vx, vy = ux * d, uy * d, vx * d, vy * d  # travel direction; right lane = -v
            half = w - .5 if r.t.get("oneway") == "yes" else w / 2 - .3; c0 = w / 2 - .25 if r.t.get("oneway") == "yes" else -.1
            if hw == "give_way":  # hajtaender, points towards the yielding driver
                k = int(half / .75)
                for j in range(k):
                    o = c0 - (j + .5) * .75
                    bx, by, tx, ty = x + vx * o, y + vy * o, x + vx * o - ux * .6, y + vy * o - uy * .6
                    out.append((bx + vx * .25, by + vy * .25, bx - vx * .25, by - vy * .25, tx, ty, tx, ty))
            else:
                out.append(quad((x + vx * c0, y + vy * c0), (x + vx * (c0 - half), y + vy * (c0 - half)), .3 if hw == "traffic_signals" else .5))
    return np.array(out, float) if out else np.zeros((0, 8))


def nav_graph(roads, node_use, urban_of, hgt):
    """Directed-capable routing graph; edges are split at every shared OSM node."""
    ids = {}; nodes = []; edges = []

    def nid(osm, c):
        if osm not in ids:
            ids[osm] = len(nodes); nodes.append([osm, round(c[0], 2), round(c[1], 2), round(float(hgt(c[0], c[1])[0]), 2)])
        return ids[osm]
    for r in roads:
        if not r.nodes or len(r.nodes) != len(r.g.coords): continue
        c = list(r.g.coords); start = 0
        for i in range(1, len(c)):
            if i == len(c) - 1 or node_use.get(r.nodes[i], 0) >= 2:
                seg = c[start:i + 1]
                one = r.t.get("oneway"); ow = 1 if one == "yes" or r.t.get("junction") in ("roundabout", "circular") or r.t["highway"].startswith("motorway") else (-1 if one == "-1" else 0)
                edges.append(dict(a=nid(r.nodes[start], seg[0]), b=nid(r.nodes[i], seg[-1]), c=r.t["highway"], n=r.t.get("name") or (r.t.get("ref", "").split(";")[0] if r.t["highway"] in ("motorway", "trunk", "primary", "secondary") else ""),
                                  v=int(speed(r.t, urban_of(r))), o=ow, w=round(width(r.t), 1), l=int(num(r.t.get("lanes"), 0) or 0),
                                  r=int(r.t.get("junction") == "roundabout"), car=int(CLASSES[r.t["highway"]][3] and r.t.get("access") not in ("no",) and r.t.get("motor_vehicle") != "no"),
                                  id=r.id, len=round(LineString(seg).length, 1), p=[[round(x, 2), round(y, 2)] for x, y, *_ in seg]))
                start = i
    return dict(nodes=nodes, edges=edges)


def split(t):
    """One of two carriageways of a larger road, perhaps: which way it goes, 1 or -1, else 0."""
    h = t.get("highway")
    if h not in MAJOR or t.get("junction") in ("roundabout", "circular"): return 0
    return -1 if t.get("oneway") == "-1" else 1 if t.get("oneway") == "yes" or h == "motorway" and t.get("oneway") != "no" else 0


def medians(roads, step=8, most=12):
    """What lies between the two carriageways of a road, up to 12 m wide: (polygons, [(line along the middle, whether there is a guard rail)]).
    Found by looking to both sides for a road the other way, so it holds for left-hand traffic too."""
    W = [(r, split(r.t)) for r in roads]; W = [(r, d) for r, d in W if d and r.g.length > 1]
    if len(W) < 2: return [], []
    tree = shapely.STRtree([r.g for r, _ in W]); P, L = [], []
    def way(g, s, d): a, b = g.interpolate(max(0, s - .5)), g.interpolate(min(g.length, s + .5)); n = math.hypot(b.x - a.x, b.y - a.y) or 1; return (b.x - a.x) / n * d, (b.y - a.y) / n * d
    for i, (r, d) in enumerate(W):
        n = max(1, round(r.g.length / step)); fast = r.t["highway"] in ("motorway", "trunk") or (num(r.t.get("maxspeed")) or 0) >= 80
        for side in (1, -1):
            run = []
            for k in range(n + 1):
                s = r.g.length * k / n; p = r.g.interpolate(s); u = way(r.g, s, d); v = (-u[1] * side, u[0] * side); w = width(r.t) / 2; hit = None
                ray = LineString([(p.x + v[0], p.y + v[1]), (p.x + v[0] * (w + most + 10), p.y + v[1] * (w + most + 10))])
                for j in tree.query(ray, "intersects"):
                    if j == i: continue
                    o, e = W[j]; q = o.g.intersection(ray); q = q if q.geom_type == "Point" else q.centroid; f = way(o.g, o.g.project(q), e)
                    if f[0] * u[0] + f[1] * u[1] > -.9: continue
                    m = p.distance(q)
                    if hit is None or m < hit[0]: hit = (m, j, width(o.t) / 2)
                gap = hit[0] - w - hit[2] if hit else 0
                if hit and hit[1] > i and .8 <= gap <= most: run.append([(p.x + v[0] * m, p.y + v[1] * m) for m in (w - .3, w + gap / 2, w + gap + .3)]); continue   # the pair is seen from both: once is enough
                if len(run) > 1: P.append(run)
                L += [(LineString([x[1] for x in run]), fast)] if len(run) > 1 else []; run = []
            if len(run) > 1: P.append(run); L.append((LineString([x[1] for x in run]), fast))
    Q = [shapely.make_valid(shapely.Polygon([a[0], b[0], b[2], a[2]])) for run in P for a, b in zip(run, run[1:])]
    own = {id(r) for r, _ in W}; over = [r.g.buffer(width(r.t) / 2 + 1, cap_style="flat") for r in roads if id(r) not in own]; O = shapely.STRtree(over) if over else None; M = []
    for g, fast in L:   # open wherever anything crosses, also a turning place or a path
        z = [over[k] for k in O.query(g, "intersects")] if O else []; M += [(m, fast) for m in lines(g.difference(unary_union(z)) if z else g) if m.length > 2]
    return [q for q in Q if q.area > .5], M
