"""Region build: raw geodata -> engine-neutral semantic tiles.

  python -m dkgeo.build naestved [--tiles 1351_12248,...] [--stage prep|tiles|all]

Tile = zlib( 'DKT1' u32 nchunks { 4cc u32 len bytes }* ). Local metres (x east, y north) from the tile's SW corner.
Quantised 2D coords are u16 = (m + 50) * 100.
"""
import argparse, gzip, json, math, pickle, struct, sys, time, zlib
from collections import Counter, defaultdict
from concurrent.futures import ProcessPoolExecutor
import numpy as np, shapely
from shapely import STRtree
from shapely.geometry import LineString, Point, Polygon, box, MultiPoint
from shapely.ops import unary_union
import mapbox_earcut as earcut
from .region import Region, TILE, WORLD, crs, tile_file
from . import fetch, features, roads as R, raster as T, buildings as BLD
from .features import polys, lines
from .buildings import h01

CELL = 4.0


def log(t0, *a): print(f"[{time.time()-t0:6.1f}s]", *a, flush=True)


# ---------------------------------------------------------------- region stage
def prep(reg):
    t0 = time.time(); feats = features.parse(fetch.load_osm(reg)); log(t0, len(feats), "features")
    grid = T.Grid(reg); bx = box(reg.e0 - 40, reg.n0 - 40, reg.e1 + 40, reg.n1 + 40)
    dtm = T.terrain(grid); log(t0, "terrain", dtm.shape, float(dtm.min()), float(dtm.max()))

    pts = [f for f in feats if f.kind == "point"]
    roads = [f for f in feats if R.is_road(f)]
    if not any(r.t.get("bridge") in (None, "no") for r in roads): roads.append(features.F(0, "line", dict(highway="service"), LineString([(reg.e0 - 9e5, reg.n0), (reg.e0 - 9e5 + 9, reg.n0)])))   # nothing but sea or forest: one road far away keeps the sums going
    ground = [r for r in roads if r.t.get("bridge") in (None, "no")]; bridges = [r for r in roads if r.t.get("bridge") not in (None, "no")]
    node_use = Counter()
    for r in roads:
        if R.CLASSES[r.t["highway"]][3]:
            for i, n in enumerate(r.nodes or []): node_use[n] += 1 if i in (0, len(r.nodes) - 1) else 2
    built = unary_union([f.g.buffer(15) for f in feats if f.kind == "area" and f.t.get("landuse") in ("residential", "commercial", "retail", "industrial")])
    shapely.prepare(built)
    urb = {r.id: built.contains(r.g.interpolate(.5, normalized=True)) for r in roads}; urban = lambda r: urb[r.id]

    # water
    sea = features.sea_polygon(feats, bx)
    wp = [f.g for f in feats if f.kind == "area" and (f.t.get("natural") == "water" or f.t.get("waterway") in ("riverbank", "dock"))]
    ws = [f.g.buffer({"river": 5, "stream": 1.6}[f.t["waterway"]]) for f in feats if f.kind == "line" and f.t.get("waterway") in ("river", "stream") and f.t.get("tunnel") in (None, "no")]
    wat = unary_union(wp + ws + ([sea] if sea is not None else []))
    if reg.high: dtm = T.under_high(grid, dtm, [(r.g, reg.high[r.id]) for r in bridges if r.id in reg.high])
    wmask = grid.mask([wat]); lvl, bed = T.water(dtm, wmask); log(t0, f"water {wat.area/1e6:.2f} km2, sea {(sea.area if sea is not None else 0)/1e6:.2f} km2")
    vis = [r for r in ground if R.CLASSES[r.t["highway"]][3] or r.t["highway"] in ("pedestrian", "cycleway")]
    allrail = [f for f in feats if f.kind == "line" and f.t.get("railway") == "rail" and f.t.get("tunnel") != "yes"]; isb = lambda f: f.t.get("bridge") not in (None, "no")
    spans = bridges + [f for f in allrail if isb(f)]; decks = [(r.g, R.width(r.t) if "highway" in r.t else 3.6) for r in spans];
    hgt = T.condition_roads(grid, bed, vis, R.width, {(round(c[0], 1), round(c[1], 1)) for r in bridges if R.CLASSES[r.t["highway"]][3] for c in (r.g.coords[0], r.g.coords[-1])}, {(round(f.g.coords[e][0], 1), round(f.g.coords[e][1], 1)) for f in feats if f.kind == "line" and "highway" in f.t and f.id in getattr(reg, "bore", {}) for e in (0, -1) if reg.bore[f.id]["open"][e]}, decks, {(round(f.g.coords[-e][0], 1), round(f.g.coords[-e][1], 1)): reg.bore[f.id]["hz"][-e][1] for f in feats if f.kind == "line" and "highway" in f.t and f.id in getattr(reg, "bore", {}) for e in (0, 1) if reg.bore[f.id].get("sunk", (0, 0))[e]}); hgt = np.where(wmask, bed, hgt); log(t0, "roads conditioned into terrain")
    ends, inner = T.bridge_ends(grid, hgt, decks, reg.known, [r.g for r in ground] + [f.g for f in allrail if not isb(f)])
    foot = ("footway", "path", "cycleway", "steps", "pedestrian", "bridleway"); high = T.lift_low(grid, hgt, decks, ends, [r.t.get("highway") in foot for r in spans], [(r.g, R.width(r.t)) for r in ground if r.t["highway"] not in foot]); high.update({i: reg.high[f.id] for i, f in enumerate(spans) if f.id in reg.high}); lay = [i for i in range(len(decks)) if i not in high]
    hgt, nu = T.clear_bridges(grid, hgt, [decks[i] for i in lay], [ends[i] for i in lay], inner, [(f.g, 2.4) for f in allrail if not isb(f)] + [(r.g, R.width(r.t) / 2 + .8) for r in ground]); hgt = np.where(wmask, np.minimum(hgt, bed), hgt); log(t0, len(decks), "bridge spans,", nu, "crossings kept level beneath them")
    bore = {}; hole = None; way = {f.id: f for f in feats if f.kind == "line" and f.id in getattr(reg, "bore", {}) and "highway" in f.t}
    if way:
        for i, f in way.items():   # the floor meets the road outside
            b = reg.bore[i]; d, z = np.array(b["hz"]).T; L = f.g.length; c = np.asarray(f.g.coords)[:, :2]
            for e, (at, o, n) in enumerate(((0, c[0], c[1]), (L, c[-1], c[-2]))):
                x, y = o + (o - n) / max(.1, math.dist(o, n)) * 3
                if b["open"][e] and reg.e0 < x < reg.e1 and reg.n0 < y < reg.n1: z = z + (float(grid.sample(hgt, np.array([x]), np.array([y]))[0]) - (z[0] if e == 0 else z[-1])) * np.maximum(0, 1 - np.abs(d - at) / 60)
            bore[i] = np.column_stack([d, z])
        hgt, hole = T.dig(grid, hgt, [(f.g, R.width(f.t), bore[i], reg.bore[i]["open"]) for i, f in way.items()]); log(t0, len(way), "tunnels")
    deckp = [g.buffer(w / 2 + .5, cap_style="flat") for g, w in decks]
    cls = T.classes(grid, feats, sea, wmask)
    town = grid.mask([unary_union([r.g for r in roads if r.t["highway"] == "pedestrian" and r.g.length > 25]).buffer(70)]); cls[town & (cls == T.LAWN) & grid.mask([f.g for f in feats if f.kind == "area" and f.t.get("landuse") == "residential"]) & ~grid.mask([f.g for f in feats if f.kind == "area" and (f.t.get("leisure") or f.t.get("landuse") in ("grass", "cemetery"))])] = T.PAVED  # courtyards
    if decks: under = grid.mask([g.buffer(w / 2 + 3.5) for g, w in decks]); cls[under & ((cls == T.FOREST) | (cls == T.SCRUB))] = T.GRASS   # no tree grows up through a bridge
    if hole is not None: cls = np.where(hole, cls | 64, cls)   # no ground here: the mouth of a tunnel
    H = lambda x, y: grid.sample(hgt, x, y)

    # buildings
    core_ways = [r.g for r in roads if r.t["highway"] == "pedestrian" and r.g.length > 25]
    core = unary_union(core_ways) if core_ways else Point(reg.e0, reg.n0).buffer(1)
    addr = [f for f in feats if "addr:housenumber" in f.t and f.t.get("addr:street")]
    apts = [f.g if f.kind == "point" else f.g.representative_point() for f in addr]
    feats_b = [f for f in feats if f.id != 325152683]   # the water tower on Østre Ringvej is a model of its own (sites.py)
    blds = BLD.classify(feats_b, core, apts); log(t0, len(blds), "buildings", dict(Counter(b["use"] for b in blds)), "roofs", dict(Counter(b["roof"] for b in blds)))
    # a main road and the mouth of a tunnel are kept free: what stands across them is cut, except roofs on posts
    clear = [r.g.buffer(R.width(r.t) / 2 + 1.2, cap_style="flat") for r in ground if r.t["highway"].split("_")[0] in ("motorway", "trunk", "primary", "secondary") and r.id not in way]
    for i, f in way.items():
        q = np.asarray(f.g.coords)[:, :2]; clear += [LineString([o + (o - n) / max(.1, math.dist(o, n)) * 25, o - (o - n) / max(.1, math.dist(o, n)) * 6]).buffer(R.width(f.t) / 2 + 2.5, cap_style="flat") for m, o, n in ((reg.bore[i]["open"][0], q[0], q[1]), (reg.bore[i]["open"][1], q[-1], q[-2])) if m]
    if clear:
        ct = STRtree(clear); left = []; cut_ = 0
        for b in blds:
            near = [clear[k] for k in ct.query(b["p"], "intersects")] if not b["open"] else []
            if not near or b["p"].intersection(u := unary_union(near)).area < 2: left.append(b); continue
            cut_ += 1; left += [{**b, "p": g, "roof": "flat", "rects": None, "inset": None, "tower": None} for g in polys(b["p"].difference(u).buffer(-.4, join_style="mitre").buffer(.4, join_style="mitre")) if g.area > 12]
        blds = left; log(t0, cut_, "buildings cut free of main roads")
    for b in blds:
        c = np.asarray(b["p"].exterior.coords); z = H(c[:, 0], c[:, 1]); b["z"] = round(float(np.percentile(z, 70)), 2); b["zmin"] = round(float(z.min()), 2)
    btree = STRtree([b["p"] for b in blds])

    # surface polygons (region-wide lists; unions are done per tile)
    surf = [[] for _ in range(9)]
    for r in ground:
        w = R.width(r.t); L = R.layer_of(r.t); flat = r.t["highway"] in ("service", "track")
        surf[L].append(r.g.buffer(w / 2, quad_segs=6, cap_style="round"))
        if L == R.ASPHALT:
            cyc = {r.t.get("cycleway"), r.t.get("cycleway:both"), r.t.get("cycleway:right"), r.t.get("cycleway:left")}; o = w / 2
            if "track" in cyc: o += 1.9; surf[R.CYCLE].append(r.g.buffer(o, cap_style="flat"))
            sw = r.t.get("sidewalk", r.t.get("sidewalk:both"))
            if sw in ("both", "yes", "left", "right") or sw is None and urban(r) and r.t["highway"].split("_")[0] in ("residential", "tertiary", "secondary", "primary", "unclassified"):
                surf[R.SIDEWALK].append(r.g.buffer(o + 1.8, cap_style="flat") if sw not in ("left", "right") else r.g.buffer((o + 1.8) * (1 if sw == "left" else -1), single_sided=True))
    for f in feats:
        if f.kind != "area": continue
        t = f.t
        if t.get("amenity") in ("parking", "bicycle_parking") and t.get("parking") not in ("underground", "multi-storey", "rooftop"): surf[R.GRAVEL if t.get("surface") in R.LOOSE else R.SERVICE].append(f.g)
        elif t.get("highway") in ("pedestrian", "footway", "platform") or t.get("place") == "square": surf[R.PEDESTRIAN].append(f.g)
        elif t.get("highway") in ("service", "residential", "rest_area"): surf[R.SERVICE].append(f.g)
        elif t.get("railway") == "platform": surf[R.PLATFORM].append(f.g)
    rails = [f for f in feats if f.kind == "line" and f.t.get("railway") == "rail" and f.t.get("tunnel") != "yes"]
    surf[R.BALLAST] = [f.g.buffer(1.75, cap_style="flat") for f in rails if f.t.get("bridge") in (None, "no")]

    # garden plots: hedges, fences, driveways (inferred, cadastre is not in the data)
    lin = [dict(k=f.t["barrier"], g=f.g, h=R.num(f.t.get("height"), {"hedge": 1.7, "wall": 1.4, "fence": 1.3}.get(f.t["barrier"], .8)), s="osm")
           for f in feats if f.kind == "line" and f.t.get("barrier") in ("hedge", "fence", "wall", "guard_rail", "retaining_wall")]
    med, mid = R.medians(ground); rail = unary_union([l["g"] for l in lin if l["k"] in ("guard_rail", "wall", "retaining_wall")]).buffer(4)
    for g, fast in mid:
        if fast: lin += [dict(k="guard_rail", g=l, h=.75, s="inferred") for l in lines(g.simplify(.05).difference(rail))]   # cut at roads and bridges below, like the others
    corridor = unary_union([r.g.buffer(R.width(r.t) / 2 + (2.1 if urban(r) and R.layer_of(r.t) == R.ASPHALT else .5)) for r in ground if r.t["highway"] != "track"])
    shapely.prepare(corridor)
    homes = [b for b in blds if b["use"] in ("house", "terrace") and b["addr"]]; hp = [b["p"].centroid for b in homes]
    res = unary_union([f.g for f in feats if f.kind == "area" and f.t.get("landuse") == "residential"])
    res = res.difference(unary_union([wat] + [f.g for f in feats if f.kind == "area" and (f.t.get("leisure") or f.t.get("natural") in ("wood", "scrub", "grassland", "wetland", "heath", "beach") or f.t.get("amenity") or f.t.get("place") == "square" or f.t.get("landuse") in ("forest", "meadow", "grass", "cemetery", "retail", "commercial"))])); drv = []; gates = []
    street = [r for r in ground if R.layer_of(r.t) == R.ASPHALT or r.t["highway"] in ("service", "living_street")]; st = STRtree([r.g for r in street])
    for b, c in zip(homes, hp):
        if b["use"] != "house" or not street: continue   # an island without roads
        r = street[st.nearest(c)]; q = r.g.interpolate(r.g.project(c)); d = q.distance(b["p"])
        if not 3 < d < 40: continue
        e = shapely.shortest_line(b["p"], q).coords; ux, uy = q.x - e[0][0], q.y - e[0][1]; n = math.hypot(ux, uy); s = (h01(b["id"], "dr") - .5) * 7
        ox, oy = -uy / n * s, ux / n * s; l = LineString([(e[0][0] + ox, e[0][1] + oy), (q.x + ox, q.y + oy)])
        drv.append(l.buffer(1.5, cap_style="flat")); gates.append(l.buffer(2.1))
    surf[R.DRIVEWAY] = drv
    if len(hp) > 4:
        vor = shapely.voronoi_polygons(MultiPoint(hp), only_edges=True); keep = res.intersection(MultiPoint(hp).buffer(26)).difference(corridor)
        front = corridor.buffer(.45).boundary.intersection(keep); side = vor.intersection(keep.buffer(-.4)); near = STRtree(hp)
        obs = [b["p"].buffer(.9) for b in blds]; cut_b = _cutter(obs); cut_all = _cutter(obs + gates)
        for what, ln in (("side", side), ("front", front)):
            for l in lines(shapely.line_merge(ln) if ln.geom_type != "LineString" else ln):
                pieces = [LineString(s) for s in _split(l, 18)] if what == "front" else [l]
                for q in pieces:
                    i = near.nearest(q.interpolate(.5, normalized=True)); v = h01(homes[i]["id"], what)
                    k = "hedge" if v < .62 else "fence" if v < .78 else None
                    if k and hp[i].distance(q) < 28:
                        for m in lines((cut_all if what == "front" else cut_b)(q)):
                            if m.length > 1.5: lin.append(dict(k=k, g=m.simplify(.1), h=round((1.1 if what == "front" else 1.6) + .5 * h01(homes[i]["id"], "hh"), 2), s="inferred"))
    log(t0, len(lin), "hedges/fences", len(drv), "driveways")
    if len(homes) > 200 and len(lin) < len(homes) and not reg.name.startswith("cell_"): raise SystemExit("garden boundaries missing: exclusion mask probably covers the town")

    # bridges: straight-graded decks between their ends
    cut = _cutter(deckp + [f.g.buffer(R.width(f.t) / 2 + 2, cap_style="square") for f in way.values()] + [r.g.buffer(R.width(r.t) / 2, cap_style="flat") for r in ground if R.layer_of(r.t) == R.ASPHALT]); n0 = len(lin); nl = []
    for l in lin: nl += [dict(l, g=m) for m in lines(cut(l["g"])) if m.length > .8]
    one = lambda t: t.get("oneway") == "yes" or t["highway"].startswith("motorway"); paint = lambda r: dict(n=int(R.num(r.t.get("lanes"), 0) or (1 if one(r.t) and r.t["highway"] != "motorway" else 2))) if r.t.get("highway", "").replace("_link", "") in R.MAJOR else {}   # lanes to paint on the deck
    lin = nl; log(t0, "barriers cut at roads and bridges:", n0, "->", len(lin))
    for i, (r, (za, zb)) in enumerate(zip(spans, ends)):
        c = np.asarray(r.g.segmentize(5).coords)[:, :2]; d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))]); z = [za, zb]
        if i in high:
            ks, kz = np.array(high[i]).T; d = np.unique(np.concatenate([d, ks])); c = np.array([r.g.interpolate(v).coords[0][:2] for v in d]); lin.append(dict(k="bridge" if "highway" in r.t else "railbridge", g=LineString(np.column_stack([c, np.interp(d, ks, kz)])), h=0, w=R.width(r.t) if "highway" in r.t else 3.6, l=R.layer_of(r.t) if "highway" in r.t else R.BALLAST, s="osm", **paint(r))); continue
        lin.append(dict(k="bridge" if "highway" in r.t else "railbridge", g=LineString(np.column_stack([c, np.interp(d, d[[0, -1]], z)])), h=0, w=R.width(r.t) if "highway" in r.t else 3.6, l=R.layer_of(r.t) if "highway" in r.t else R.BALLAST, s="osm", **paint(r)))
    # no railing where the edge of a deck lies in another carriageway at the same height: there the two are one road
    db = [l for l in lin if l["k"] == "bridge"]; car = [l for l in db if l["w"] >= 4 and l["l"] == R.ASPHALT]; rd_ = [r for r in ground if R.CLASSES[r.t["highway"]][3] and R.layer_of(r.t) == R.ASPHALT]; pol = [l["g"].buffer(l["w"] / 2 - .2, cap_style="flat") for l in car] + [r.g.buffer(R.width(r.t) / 2 - .2, cap_style="flat") for r in rd_]; pt_ = STRtree(pol); no = 0
    for l in db:
        c = np.asarray(l["g"].coords); l["nr"] = []
        for a, b in zip(c, c[1:]):
            m = (a + b) / 2; L = math.dist(a[:2], b[:2])
            if L < .05: continue
            u = np.array([a[1] - b[1], b[0] - a[0]]) / L * (l["w"] / 2 + .5)
            for sd in (-1, 1):
                q = m[:2] + u * sd; Q = Point(q)
                for k in pt_.query(Q, "intersects"):
                    if k < len(car):
                        o = car[k]
                        if o is l: continue
                        z_ = np.asarray(o["g"].coords); z = float(np.interp(o["g"].project(Q), np.concatenate([[0], np.cumsum(np.hypot(*np.diff(z_[:, :2], axis=0).T))]), z_[:, 2]))
                    else: z = float(H(np.array([q[0]]), np.array([q[1]]))[0])
                    if abs(z - m[2]) < 1.5: l["nr"].append((float(m[0]), float(m[1]), sd)); no += 1; break
    log(t0, no, "pieces of railing left out")
    lin += getattr(reg, "extra", [])
    def wings(i, o, u, w):   # how far the wall reaches to the right and left of a mouth: not across the tube beside it
        out = []
        for sd in (-1, 1):
            k = 0.
            while k < 5 and not any(j != i and g.g.distance(Point(*(o - u + np.array([-u[1], u[0]]) * sd * (w / 2 + .7 + k + .25)))) < R.width(g.t) / 2 + .7 for j, g in way.items()): k += .25
            out.append(round(k, 2))
        return out
    def shared(i, f, c, hz):   # where a tunnel divides, the wall of one tube would stand across the other: in steps of 2 m, and without what lies inside another
        near = [(g.g, R.width(g.t) / 2 + .5, bore[j]) for j, g in way.items() if j != i and g.g.distance(f.g) < (R.width(g.t) + R.width(f.t)) / 2 + 1.4]; z = hz[:, 1]; d = hz[:, 0]; nr = []
        if near:
            q = np.unique(np.concatenate([d, np.arange(0, f.g.length, 2)])); P = [f.g.interpolate(v) for v in q]; m = np.array([any(g.distance(p) < w + R.width(f.t) for g, w, _ in near) for p in P]) | np.isin(q, d); q = q[m]; z = np.interp(q, d, z); c = np.array([f.g.interpolate(v).coords[0][:2] for v in q])
            for a, b, h in zip(c, c[1:], (z[1:] + z[:-1]) / 2):
                L = math.dist(a, b)
                if L < .05: continue
                u = np.array([a[1] - b[1], b[0] - a[0]]) / L * (R.width(f.t) / 2 + .7)
                for sd in (-1, 1):
                    if any(g.distance(Q := Point((a + b) / 2 + u * sd)) < w and .3 < (v := g.project(Q)) < g.length - .3 and abs(np.interp(v, *k.T) - h) < 3 for g, w, k in near): nr.append((*((a + b) / 2), sd))
        return LineString(np.column_stack([c, z])), nr
    for i, f in way.items():
        m = reg.bore[i]["open"]; c = np.array([f.g.interpolate(v).coords[0][:2] for v in bore[i][:, 0]]); q = np.asarray(f.g.coords)[:, :2]; tube, nr = shared(i, f, c, bore[i]); lin.append(dict(k="tunnel", c=reg.bore[i].get("look", 0), g=tube, nr=nr, h=0, w=R.width(f.t), s="osm", **(paint(f) or dict(n=1))))
        for e, (o, n, z) in enumerate(((q[0], q[1], bore[i][0, 1]), (q[-1], q[-2], bore[i][-1, 1]))):   # the wall around the mouth: a short line pointing out of it
            if m[e]: u = (o - n) / max(.1, math.dist(o, n)); lin.append(dict(k="portal", a=wings(i, o, u, R.width(f.t)), g=LineString([(*o, z), (*(o + u * .4), z)]), h=0, w=R.width(f.t), s="osm"))
    lin += [dict(k="rail", g=f.g, h=0, s="osm") for f in rails]
    lin += [dict(k="powerline", g=f.g, h=0, s="osm") for f in feats if f.kind == "line" and f.t.get("power") == "line"]

    # props
    props = []; P = lambda k, x, y, a=0., s=1., src="osm", **kw: props.append(dict(k=k, x=float(x), y=float(y), a=round(a, 3), s=round(s, 2), src=src, **kw))
    rt = STRtree([r.g for r in street])

    def roadside(p, extra):
        if not street: return 0., p, 0., None   # an island without roads
        r = street[rt.nearest(p)]; s = r.g.project(p); a, b = r.g.interpolate(max(0, s - 1)), r.g.interpolate(min(r.g.length, s + 1)); ang = math.atan2(b.y - a.y, b.x - a.x)
        o = R.width(r.t) / 2 + extra; return ang, a, o, r
    for p in pts:
        t = p.t; x, y = p.g.x, p.g.y; hw = t.get("highway")
        if t.get("natural") == "tree": P("tree", x, y, s=.75 + .5 * h01(p.id), sp="conifer" if t.get("leaf_type") == "needleleaved" else "broad", hgt=R.num(t.get("height"), 0) or 0)
        elif hw in ("give_way", "stop", "traffic_signals"):
            ang, a, o, r = roadside(p.g, .7); back = t.get("direction") == "backward" or t.get("direction") is None and r and r.g.project(p.g) < r.g.length / 2 and r.t.get("oneway") != "yes"
            if back: ang += math.pi
            P(hw, x + math.sin(ang) * o, y - math.cos(ang) * o, ang)
        elif hw == "bus_stop": ang, a, o, r = roadside(p.g, 1.4); P("bus_stop", x, y, ang, name=t.get("name", ""), shelter=int(t.get("shelter") == "yes"))
        elif hw == "street_lamp": P("lamp", x, y)
        elif p.id == 1273704571: pass   # the 220 m transmitter mast is built by the game itself (sites.py)
        elif t.get("man_made") in ("flagpole", "mast", "chimney", "water_tower", "tower"): P(t["man_made"], x, y, hgt=R.num(t.get("height"), 0) or 0, **({"ty": "lattice" if "lattice" in t.get("tower:construction", "") else t.get("tower:type", "")} if {"tower:type", "tower:construction"} & t.keys() else {}))
        elif t.get("power") in ("tower", "pole"): P("pylon" if t["power"] == "tower" else "pole", x, y)
        elif t.get("amenity") in ("bench", "waste_basket", "post_box", "bicycle_parking"): P(t["amenity"], x, y, 6.28 * h01(p.id))
        elif t.get("barrier") in ("bollard", "gate", "cycle_barrier"): P(t["barrier"], x, y)
    for f in feats:
        if f.kind == "line" and f.t.get("natural") == "tree_row":
            for i, s in enumerate(np.arange(0, f.g.length, 8.)): q = f.g.interpolate(s); P("tree", q.x, q.y, s=.85 + .3 * h01(f.id, i), sp="broad", hgt=0)
    for r in ground:   # street lights (inferred): every 32 m on built-up roads
        if urban(r) and R.layer_of(r.t) == R.ASPHALT and r.t.get("lit") != "no":
            for i, s in enumerate(np.arange(12, r.g.length, 32.)):
                a, b = r.g.interpolate(s), r.g.interpolate(s + .5); ang = math.atan2(b.y - a.y, b.x - a.x); o = R.width(r.t) / 2 + 1.55; sd = 1 if r.id % 2 else -1
                x, y = a.x - math.sin(ang) * o * sd, a.y + math.cos(ang) * o * sd
                if not len(btree.query(Point(x, y), "intersects")): P("lamp", x, y, ang - sd * math.pi / 2, src="inferred")
    for b, c in zip(homes, hp):  # garden trees and flagpoles (inferred)
        for i in range(3):
            if h01(b["id"], "gt", i) < .5:
                a, d = 6.283 * h01(b["id"], "ga", i), 9 + 7 * h01(b["id"], "gd", i); q = Point(c.x + d * math.cos(a), c.y + d * math.sin(a))
                if not len(btree.query(q.buffer(2.5), "intersects")) and not corridor.intersects(q.buffer(1.5)): P("tree", q.x, q.y, s=.35 + .4 * h01(b["id"], "gs", i), src="inferred", sp="fruit", hgt=0)
        if h01(b["id"], "flag") < .1:
            q = Point(c.x + 9, c.y - 7)
            if not len(btree.query(q.buffer(1), "intersects")) and not corridor.intersects(q): P("flagpole", q.x, q.y, src="inferred", hgt=9)
    props = _clear_roads(props, [r.g.buffer(R.width(r.t) / 2, cap_style="flat") for r in ground + bridges if R.layer_of(r.t) in (R.ASPHALT, R.SERVICE)], t0)
    log(t0, len(props), "props", dict(Counter(p["k"] for p in props)))
    marks = R.markings(ground, urban, node_use, pts); log(t0, len(marks), "marking quads")

    # region-level outputs
    out = WORLD / "regions" / reg.name; out.mkdir(parents=True, exist_ok=True)
    nu = Counter(n for r in roads for n in (r.nodes or [])) if reg.shared is None else dict.fromkeys(reg.shared, 2); urb.update((i, False) for i in way); nav = R.nav_graph(roads + list(way.values()), nu, urban, H)
    prof = {**{r.id: (r.g, reg.high[r.id]) for r in bridges if r.id in reg.high}, **{i: (f.g, bore[i]) for i, f in way.items()}}
    for e in nav["edges"]:   # how high the deck of a long bridge is along the street: [metres, height]
        if e.get("id") in way: e["t"] = 1
        if e.get("id") in prof: g, hz = prof[e["id"]]; a = g.project(Point(e["p"][0])); b = a + e["len"]; ks, kz = np.array(hz).T; q = np.concatenate([[a], ks[(ks > a + 1) & (ks < b - 1)][::2], [min(b, g.length)]]); e["dz"] = [[round(float(v - a), 1), round(float(np.interp(v, ks, kz)), 2)] for v in q]
    (out / "nav.json.gz").write_bytes(gzip.compress(json.dumps(nav, ensure_ascii=False, separators=(",", ":")).encode(), 6))
    A = defaultdict(list)
    for f, p in zip(addr, apts): A[f"{f.t['addr:street']}|{f.t.get('addr:postcode','')} {f.t.get('addr:city','')}"].append([f.t["addr:housenumber"], round(p.x, 1), round(p.y, 1)])
    places = [[f.t["name"], next(k for k in ("place", "amenity", "shop", "tourism", "railway", "leisure") if k in f.t), round(f.g.centroid.x, 1), round(f.g.centroid.y, 1)] for f in feats if f.t.get("name") and {"place", "amenity", "shop", "tourism", "railway", "leisure"} & f.t.keys()]
    (out / "search.json.gz").write_bytes(gzip.compress(json.dumps(dict(addresses=A, places=places), ensure_ascii=False).encode(), 6))
    log(t0, "nav", len(nav["nodes"]), "nodes", len(nav["edges"]), "edges;", sum(map(len, A.values())), "addresses")
    c = reg.cache; np.save(c / "hgt.npy", hgt); np.save(c / "lvl.npy", lvl); np.save(c / "cls.npy", cls)
    if way:   # the paving ends at the mouth of a tunnel, or it would climb onto the ground above
        z = []
        for i, f in way.items():
            q = np.asarray(f.g.coords)[:, :2]; z += [LineString([o, o - (o - n) / max(.1, math.dist(o, n)) * 9]).buffer(R.width(f.t) / 2 + 1.8, cap_style="flat") for m, o, n in ((reg.bore[i]["open"][0], q[0], q[1]), (reg.bore[i]["open"][1], q[-1], q[-2])) if m]
        gate = {(round(f.g.coords[-e][0], 1), round(f.g.coords[-e][1], 1)) for i, f in way.items() for e in (0, 1) if reg.bore[i]["open"][e]}; L = [r for r in ground if R.CLASSES[r.t["highway"]][3]]
        for _, run in T.outward([np.asarray(r.g.coords)[:, :2] for r in L], gate, 120):   # a pavement or street beside a way down hangs over the slope, and its edge would stick into the lane
            for i, o_, d_ in run:
                g = L[i].g; w = R.width(L[i].t) / 2; s = np.arange(0, g.length - 2, 2.); s = s[d_[0] + (s if o_[0] == 0 else g.length - s) < 120]; a, b = (np.array([g.interpolate(v).coords[0][:2] for v in q]) for q in (s, s + 2)) if len(s) else (np.zeros((0, 2)),) * 2
                if not len(s): continue
                u = (b - a) / np.maximum(.1, np.hypot(*(b - a).T))[:, None]; n = np.column_stack([-u[:, 1], u[:, 0]]); m = (a + b) / 2; h0 = grid.sample(hgt, m[:, 0], m[:, 1])
                for sd in (-1, 1):
                    q = m + n * sd * (w + 2.6); up = grid.sample(hgt, q[:, 0], q[:, 1]) > h0 + .8; z += [Polygon([a_ + n_ * sd * (w + .25) - u_ * .3, b_ + n_ * sd * (w + .25) + u_ * .3, b_ + n_ * sd * (w + 2.5) + u_ * .3, a_ + n_ * sd * (w + 2.5) - u_ * .3]) for a_, b_, n_, u_ in zip(a[up], b[up], n[up], u[up])]
        z = unary_union(z + grid.free); shapely.prepare(z); surf = [[g.difference(z) if z.intersects(g) else g for g in l] for l in surf]
    pickle.dump(dict(surf=surf, med=med, wat=polys(wat.buffer(1.5).intersection(bx)), blds=blds, lin=lin, props=props, marks=marks), open(c / "prep.pkl", "wb"), protocol=5)
    log(t0, "prep done")


def bare(l, g):
    """Which sides of which pieces of a deck have no railing: {"x": [2 * piece + (1 on the left)]}, for a deck cut at the edge of a tile."""
    if not l.get("nr"): return {}
    c = np.asarray(g.coords)[:, :2]; N = np.array(l["nr"]); o = []
    for i, (a, b) in enumerate(zip(c, c[1:])):
        d = shapely.distance(shapely.points(N[:, :2]), LineString([a, b])) if math.dist(a, b) > .05 else np.full(len(N), 9.); o += sorted({2 * i + int(v > 0) for v in N[d < .3, 2]})
    return {"x": o} if o else {}


def _clear_roads(props, lanes, t0):
    """Nothing solid may stand in a carriageway. Inferred posts there are dropped; mapped ones move just outside the kerb.
    Bollards and gates stay: they block the road on purpose."""
    road = [g for g in lanes if not g.is_empty]; tr = STRtree(road); out, moved, dropped = [], 0, 0
    skip = {"bollard", "gate", "cycle_barrier", "chimney", "water_tower", "tower"}
    for q in props:
        gap = .5 + (.4 if q["k"] == "tree" else 0); p = Point(q["x"], q["y"]); hit = [] if q["k"] in skip else tr.query(p, "dwithin", gap - .15)
        for _ in range(3):
            if not len(hit): break
            if q["src"] == "inferred": break
            g = unary_union([road[i] for i in tr.query(p.buffer(12), "intersects")]); b = g.boundary; e = b.interpolate(b.project(p)); d = p.distance(e); ins = g.contains(p); vx, vy = (e.x - p.x, e.y - p.y) if ins else (p.x - e.x, p.y - e.y); n = math.hypot(vx, vy)
            if n < 1e-6 or d > 9: break
            p = Point(e.x + vx / n * gap, e.y + vy / n * gap); hit = tr.query(p, "dwithin", gap - .15)
        if len(hit): dropped += 1; continue
        if (p.x, p.y) != (q["x"], q["y"]): moved += 1; q["x"], q["y"] = p.x, p.y
        out.append(q)
    log(t0, "street furniture:", moved, "moved out of roads,", dropped, "dropped"); return out


def _cutter(geoms):
    """difference() against only the nearby geometries (same result as against their union)."""
    tr = STRtree(geoms)

    def cut(q):
        k = tr.query(q, "intersects"); return q.difference(unary_union([geoms[i] for i in k])) if len(k) else q
    return cut


def _split(l, step):
    c = np.asarray(l.segmentize(step / 3).coords); s = max(1, 3); return [c[i:i + s + 1] for i in range(0, len(c) - 1, s) if len(c[i:i + s + 1]) > 1]


# ---------------------------------------------------------------- tile stage
G = {}


def init(name):
    reg = Region.load(name); c = reg.cache; d = pickle.load(open(c / "prep.pkl", "rb")); G.update(d, reg=reg, grid=T.Grid(reg))
    for k in ("hgt", "lvl", "cls"): G[k] = np.load(c / f"{k}.npy", mmap_mode="r")
    G["st"] = [STRtree(s) for s in d["surf"]]; G["wt"] = STRtree(d["wat"]); G["med"] = d.get("med", []); G["mt"] = STRtree(G["med"]); G["lt"] = STRtree([l["g"] for l in d["lin"]]); by = defaultdict(list)
    for i, b in enumerate(d["blds"]): q = b["p"].centroid; by[int(q.x // TILE), int(q.y // TILE)].append(i)
    G["bt"] = by; G["bg"] = STRtree([b["p"] for b in d["blds"]]); pp = defaultdict(list)
    for p in d["props"]: pp[int(p["x"] // TILE), int(p["y"] // TILE)].append(p)
    G["pp"] = pp; m = d["marks"]; G["mk"] = np.floor(m.reshape(-1, 4, 2).mean(1) / TILE).astype(int) if len(m) else np.zeros((0, 2), int)


def q16(a): return np.clip(np.rint((np.asarray(a, float) + 50) * 100), 0, 65535).astype("<u2")


def triangulate(geom, x0, y0):
    """Triangulate draped on a 4 m lattice so the surface can follow the terrain. -> (verts, tris) local."""
    V, I, n = [], [], 0
    for g in polys(geom):
        if g.area < .02: continue
        a, b, c, d = g.bounds; xs = np.arange(math.floor((a - x0) / CELL), math.ceil((c - x0) / CELL)); ys = np.arange(math.floor((b - y0) / CELL), math.ceil((d - y0) / CELL))
        X, Y = (v.ravel() * CELL for v in np.meshgrid(xs, ys)); cells = shapely.box(X + x0, Y + y0, X + x0 + CELL, Y + y0 + CELL)
        shapely.prepare(g); hit = shapely.intersects(g, cells); cells, X, Y = cells[hit], X[hit], Y[hit]; full = shapely.covers(g, cells)
        if full.any():
            fx, fy = X[full], Y[full]; m = len(fx); v = np.stack([np.column_stack([fx, fy]), np.column_stack([fx + CELL, fy]), np.column_stack([fx + CELL, fy + CELL]), np.column_stack([fx, fy + CELL])], 1).reshape(-1, 2)
            k = np.arange(m)[:, None] * 4 + n; V.append(v); I.append(np.concatenate([k + [0, 1, 2], k + [0, 2, 3]])); n += len(v)
        for pc in shapely.intersection(cells[~full], g):
            for p in polys(pc):
                if p.area < 1e-3: continue
                rings = [np.asarray(r.coords)[:-1, :2] for r in (p.exterior, *p.interiors)]; v = np.concatenate(rings) - (x0, y0)
                t = earcut.triangulate_float64(v, np.cumsum([len(r) for r in rings]).astype(np.uint32)).reshape(-1, 3).astype(np.int64)
                if len(t):
                    s = np.cross(np.c_[v[t[:, 1]] - v[t[:, 0]], np.zeros(len(t))], np.c_[v[t[:, 2]] - v[t[:, 0]], np.zeros(len(t))])[:, 2]; t[s < 0] = t[s < 0][:, ::-1]
                    V.append(v); I.append(t + n); n += len(v)
    if not V: return np.zeros((0, 2)), np.zeros((0, 3), int)
    return np.concatenate(V), np.concatenate(I)


def outline(geom, tb):
    """Free edges (not on the tile border), oriented with the surface on the left."""
    out = []; x0, y0, x1, y1 = tb
    for p in polys(geom):
        for r in (shapely.geometry.polygon.orient(p).exterior, *shapely.geometry.polygon.orient(p).interiors):
            c = np.asarray(r.segmentize(CELL).coords)[:, :2]; a, b = c[:-1], c[1:]
            on = np.zeros(len(a), bool)
            for ax, v in ((0, x0), (0, x1), (1, y0), (1, y1)): on |= (abs(a[:, ax] - v) < 1e-4) & (abs(b[:, ax] - v) < 1e-4)
            out.append(np.column_stack([a, b])[~on])
    return np.concatenate(out) - (x0, y0, x0, y0) if out else np.zeros((0, 4))


def _tri(ps, x0, y0):
    V, I = [], []
    for p in ps:
        rings = [np.asarray(r.coords)[:-1, :2] for r in (p.exterior, *p.interiors)]; v = np.concatenate(rings) - (x0, y0)
        I += [int(i) + len(V) for i in earcut.triangulate_float64(v, np.cumsum([len(r) for r in rings]).astype(np.uint32))]; V += [[round(float(a), 2), round(float(b), 2)] for a, b in v]
    return V, I


def tile(key):
    ch, info = chunks(key); tx, ty = key
    raw = b"DKT1" + struct.pack("<I", len(ch)) + b"".join(t + struct.pack("<I", len(d)) + d for t, d in ch)
    f = WORLD / "tiles" / f"{tile_file(tx, ty)}.dkt"; f.parent.mkdir(parents=True, exist_ok=True); tmp = f.with_suffix(".part"); tmp.write_bytes(struct.pack("<I", len(raw)) + zlib.compress(raw, 6)); tmp.replace(f)
    return dict(id=tile_file(tx, ty), kb=f.stat().st_size // 1024, region=G["reg"].name, **info)


def chunks(key):
    """What a tile consists of: [(tag, bytes)], and some numbers about it."""
    tx, ty = key; reg, grid = G["reg"], G["grid"]; x0, y0 = tx * TILE, ty * TILE; tb = (x0, y0, x0 + TILE, y0 + TILE); bx, big = box(*tb), box(x0 - 12, y0 - 12, x0 + TILE + 12, y0 + TILE + 12)
    n = int(TILE / T.RES) + 1; i, j = int((x0 - grid.x0) / T.RES), int((y0 - grid.y0) / T.RES); hgt = np.array(G["hgt"][j:j + n, i:i + n]); cls = np.array(G["cls"][j:j + n, i:i + n]); ch = []
    get = lambda L: unary_union([G["surf"][L][k] for k in G["st"][L].query(big, "intersects")])
    med = unary_union([G["med"][k] for k in G["mt"].query(big, "intersects")])
    blds = unary_union([G["blds"][k]["p"] for k in G["bg"].query(big, "intersects")]); used = None; srf = b""; ns = 0; hard = []; tris = 0
    for L in (R.ASPHALT, R.PLATFORM, R.SERVICE, R.CYCLE, R.BALLAST, R.PEDESTRIAN, R.SIDEWALK, R.GRAVEL, R.DRIVEWAY):
        g = get(L)
        if g.is_empty: continue
        raw = g
        if L in (R.ASPHALT, R.SERVICE, R.SIDEWALK): g = g.buffer(2.5 if L == R.ASPHALT else 1, quad_segs=4).buffer(-2.5 if L == R.ASPHALT else -1, quad_segs=4)  # rounded kerb corners
        if L == R.ASPHALT and not med.is_empty: g = g.difference(med.difference(raw))   # that also closes a narrow strip between two carriageways: open it again
        if used is not None: g = g.difference(used)
        if L != R.ASPHALT: g = g.difference(blds)
        g = shapely.set_precision(g.intersection(big), .01).buffer(0)
        if L in (R.SIDEWALK, R.DRIVEWAY, R.GRAVEL): g = unary_union([p for p in polys(g) if p.area > 1])
        used = g if used is None else used.union(g); g = g.intersection(bx)
        v, t = triangulate(g, x0, y0)
        if not len(t): continue
        e = outline(g, tb); hard.append(g); ns += 1; tris += len(t)
        srf += struct.pack("<4I", L, len(v), len(t), len(e)) + q16(v).tobytes() + t.astype("<u4").tobytes() + q16(e).tobytes()
    if not med.is_empty: shapely.prepare(med); gx, gy = np.meshgrid(x0 + np.arange(n) * T.RES, y0 + np.arange(n) * T.RES); cls = np.where(shapely.contains_xy(med, gx, gy) & (cls != T.WATERBED), T.GRASS, cls).astype(np.uint8)
    if hard:
        hu = unary_union(hard); shapely.prepare(hu); gx, gy = np.meshgrid(x0 + np.arange(n) * T.RES, y0 + np.arange(n) * T.RES); cls = cls | (shapely.contains_xy(hu, gx, gy).astype(np.uint8) << 7)
    base = float(hgt.min()) - 1; ch.append((b"HGT ", struct.pack("<Iff", n, base, .01) + np.rint((hgt - base) * 100).astype("<u2").tobytes())); ch.append((b"CLS ", struct.pack("<I", n) + cls.astype(np.uint8).tobytes()))
    ch.append((b"SRF ", struct.pack("<I", ns) + srf))
    w = unary_union([G["wat"][k] for k in G["wt"].query(bx, "intersects")]).intersection(bx)
    if not w.is_empty:
        v, t = triangulate(w, x0, y0)
        if len(t): z = grid.sample(G["lvl"], v[:, 0] + x0, v[:, 1] + y0) - .08; ch.append((b"WAT ", struct.pack("<2I", len(v), len(t)) + q16(v).tobytes() + z.astype("<f4").tobytes() + t.astype("<u4").tobytes()))
    m = G["marks"][(G["mk"] == (tx, ty)).all(1)] if len(G["marks"]) else G["marks"]
    ch.append((b"MRK ", struct.pack("<I", len(m)) + q16(m - np.tile([x0, y0], 4)).tobytes()))
    ring = lambda r: [[round(a - x0, 2), round(b - y0, 2)] for a, b, *_ in list(r.coords)[:-1]]; B = []
    for k in G["bt"].get(key, []):
        b = dict(G["blds"][k]); p = shapely.geometry.polygon.orient(b.pop("p")); b["ring"] = ring(p.exterior); b["holes"] = [ring(h) for h in p.interiors]
        if b["rects"]: b["rects"] = [[round(r[0] - x0, 2), round(r[1] - y0, 2), round(r[2], 2), round(r[3], 2), round(r[4], 4)] for r in b["rects"]]
        b["cap"] = _tri([p], x0, y0)  # flat cap at eaves height: [[x, y], ...], [i, ...]
        if b["inset"]:
            top = unary_union(b["inset"]); tn = math.tan(math.radians(b["pitch"])); sk = p.difference(top)
            v, t = _tri(polys(sk), x0, y0); d = [q.distance(p.boundary) for q in shapely.points(np.array(v) + (x0, y0))] if v else []
            b["skirt"] = [[[a, c, round(0. if e < .05 else e * tn, 2)] for (a, c), e in zip(v, d)], t]; b["top"] = [_tri(b["inset"], x0, y0), round(max(d or [0]) * tn, 2)]
        c = np.asarray(p.exterior.coords)[:, :2]; m = (c[:-1] + c[1:]) / 2; dv = c[1:] - c[:-1]; ln = np.maximum(np.hypot(*dv.T), 1e-6)[:, None]; o = shapely.points(m + np.column_stack([dv[:, 1], -dv[:, 0]]) / ln * .5)
        near = [G["blds"][z]["p"] for z in G["bg"].query(p.buffer(.6), "intersects") if z != k]; b["party"] = [int(i) for i, q in enumerate(o) if any(n.contains(q) for n in near)]
        if b["inset"]: b["inset"] = [[ring(q.exterior), *[ring(h) for h in q.interiors]] for q in map(shapely.geometry.polygon.orient, b["inset"])]
        if b["tower"]: t = b["tower"]; b["tower"] = [round(t[0] - x0, 2), round(t[1] - y0, 2), round(t[2], 2), round(t[3], 4), t[4]]
        if abs(b["id"]) in BLD.OWN: n_, ox, oy, an = BLD.OWN[abs(b["id"])]; b["use"] = n_; b["own"] = [round(ox - x0, 2), round(oy - y0, 2), an]
        B.append(b)
    Ln = []
    for k in G["lt"].query(bx, "intersects"):
        l = G["lin"][k]
        for g in lines(l["g"].intersection(bx)): Ln.append({**{a: b for a, b in l.items() if a not in ("g", "nr")}, **bare(l, g), "p": [[round(c[0] - x0, 2), round(c[1] - y0, 2), *([round(c[2], 2)] if len(c) > 2 else [])] for c in g.coords]})
    Pp = [{**p, "x": round(p["x"] - x0, 2), "y": round(p["y"] - y0, 2)} for p in G["pp"].get(key, [])]
    for tag, o in ((b"BLD ", B), (b"LIN ", Ln), (b"PRP ", Pp)): ch.append((tag, json.dumps(o, ensure_ascii=False, separators=(",", ":")).encode()))
    return ch, dict(tris=tris, blds=len(B), props=len(Pp))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("region"); ap.add_argument("--tiles"); ap.add_argument("--stage", default="all"); ap.add_argument("--workers", type=int, default=5); a = ap.parse_args()
    reg = Region.load(a.region); (WORLD / "tiles").mkdir(parents=True, exist_ok=True)
    if a.stage in ("all", "fetch"): fetch.fetch_osm(reg); fetch.fetch_dem(reg)
    if a.stage in ("all", "prep"): prep(reg)
    if a.stage in ("all", "tiles"):
        t0 = time.time(); keys = [tuple(map(int, s.split("_"))) for s in a.tiles.split(",")] if a.tiles else reg.tiles()
        if len(keys) < 4: init(a.region); res = [tile(k) for k in keys]
        else:
            res = []
            with ProcessPoolExecutor(a.workers, initializer=init, initargs=(a.region,)) as ex:
                for r in ex.map(tile, keys, chunksize=4):
                    res.append(r)
                    if len(res) % 80 == 0: log(t0, len(res), "/", len(keys), "tiles")
        mf = WORLD / "manifest.json"; m = json.loads(mf.read_text("utf-8")) if mf.exists() else dict(format="DKT1", crs=crs(32), tile_size=TILE, regions={}, tiles={})
        m["tiles"].update({r.pop("id"): r for r in res}); m["regions"][reg.name] = dict(bounds=[reg.e0, reg.n0, reg.e1, reg.n1], spawn=reg.spawn, zone=reg.zone); mf.write_text(json.dumps(m, indent=1), "utf-8")
        log(t0, f"{len(res)} tiles, {sum(r['kb'] for r in res)/1024:.1f} MB, {sum(r['tris'] for r in res)/1e6:.2f} M surface tris, {sum(r['blds'] for r in res)} buildings")


if __name__ == "__main__": main()
