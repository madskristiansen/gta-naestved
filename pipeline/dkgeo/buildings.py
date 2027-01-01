"""Danish building model from footprints. Everything not in the source data is inferred
deterministically and marked as such (src.height / src.style = 'osm' | 'inferred')."""
import json
import math
from pathlib import Path
import numpy as np
from shapely.geometry import Polygon, Point, box
from shapely import STRtree, affinity
from .roads import num


SEEN = json.loads((Path(__file__).parent / "seen.json").read_text())   # walls as they are on open street pictures (docs/SOURCES.md): {id in OpenStreetMap: kind of wall}

def h01(*k):
    """Deterministic hash -> [0,1)."""
    v = 1469598103934665603
    for a in k:
        for b in str(a).encode(): v = ((v ^ b) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    v ^= v >> 33; v = v * 0xff51afd7ed558ccd & 0xFFFFFFFFFFFFFFFF; v ^= v >> 33
    return (v >> 11) / 2 ** 53


def frame(p):
    """Dominant wall direction (length weighted, modulo 90 deg)."""
    c = np.asarray(p.exterior.coords)[:, :2]; d = np.diff(c, axis=0); L = np.hypot(d[:, 0], d[:, 1])
    a = np.arctan2(d[:, 1], d[:, 0]); return math.atan2((L * np.sin(4 * a)).sum(), (L * np.cos(4 * a)).sum()) / 4


def roof_rects(p):
    """Decompose a near-rectilinear footprint into maximal rectangles for intersecting gables.
    Returns [(cx, cy, half_len, half_width, angle)] or None if the shape doesn't fit."""
    a = frame(p); q = affinity.rotate(p, -a, origin=(0, 0), use_radians=True)
    c = np.asarray(q.exterior.coords)[:-1, :2]

    def snap(v):
        s = np.sort(v); g = [[s[0]]]
        for x in s[1:]: g[-1].append(x) if x - g[-1][-1] < .9 else g.append([x])
        return [float(np.mean(k)) for k in g]
    xs, ys = snap(c[:, 0]), snap(c[:, 1])
    if not (2 <= len(xs) <= 9 and 2 <= len(ys) <= 9): return None
    nx, ny = len(xs) - 1, len(ys) - 1
    occ = [[q.contains(Point((xs[i] + xs[i + 1]) / 2, (ys[j] + ys[j + 1]) / 2)) for i in range(nx)] for j in range(ny)]
    cov = sum((xs[i + 1] - xs[i]) * (ys[j + 1] - ys[j]) for j in range(ny) for i in range(nx) if occ[j][i])
    if abs(cov - q.area) > .1 * q.area: return None
    R = []
    for i0 in range(nx):
        for i1 in range(i0, nx):
            for j0 in range(ny):
                for j1 in range(j0, ny):
                    if all(occ[j][i] for j in range(j0, j1 + 1) for i in range(i0, i1 + 1)): R.append((i0, i1, j0, j1))
    R = [r for r in R if not any(s != r and s[0] <= r[0] and s[1] >= r[1] and s[2] <= r[2] and s[3] >= r[3] for s in R)]
    R.sort(key=lambda r: -(xs[r[1] + 1] - xs[r[0]]) * (ys[r[3] + 1] - ys[r[2]]))
    left = {(i, j) for j in range(ny) for i in range(nx) if occ[j][i]}; out = []
    for i0, i1, j0, j1 in R:
        cells = {(i, j) for i in range(i0, i1 + 1) for j in range(j0, j1 + 1)}
        new = cells & left
        if not new: continue
        ar = lambda k: sum((xs[i + 1] - xs[i]) * (ys[j + 1] - ys[j]) for i, j in k)
        if out and ar(new) < .3 * ar(cells) and ar(new) < 14: continue  # small notch: no extra ridge, engine caps it flat
        left -= cells; w, h = xs[i1 + 1] - xs[i0], ys[j1 + 1] - ys[j0]
        if min(w, h) < 1.2: continue
        cx, cy = (xs[i0] + xs[i1 + 1]) / 2, (ys[j0] + ys[j1 + 1]) / 2; ca, sa = math.cos(a), math.sin(a)
        ang = a if w >= h else a + math.pi / 2
        out.append((cx * ca - cy * sa, cx * sa + cy * ca, max(w, h) / 2, min(w, h) / 2, ang))
    return out[:6] or None


# buildings with a shape of their own in the game (DkMesh.cpp): OSM id -> name there, origin (EPSG:25832) and direction of the plan
OWN = {5994375: ("holsted", 676625.1, 6126300.2, 16.8)}
HOUSE = {"detached", "house", "residential", "semidetached_house", "bungalow", "farm", "allotment_house"}
SMALL = {"shed", "garage", "garages", "carport", "roof", "service", "greenhouse", "hut"}
HALL = {"industrial", "warehouse", "retail", "supermarket", "commercial", "barn", "farm_auxiliary", "hangar", "sports_centre", "stable", "cowshed"}


def classify(feats, core, addr_pts):
    """Returns the list of semantic buildings (dicts) with global coordinates."""
    B = [f for f in feats if f.kind == "area" and f.t.get("building") not in (None, "no", "bridge", "bunker", "staircase", "construction") and "bridge:support" not in f.t and f.g.area > 4]
    zones = [f for f in feats if f.kind == "area" and f.t.get("landuse") in ("residential", "industrial", "commercial", "retail", "farmyard", "farmland", "allotments")]
    zt = STRtree([z.g for z in zones]); at = STRtree(addr_pts); bt = STRtree([b.g for b in B]); out = []
    for bi, f in enumerate(B):
        t, p = f.t, f.g.simplify(.12); 
        if p.geom_type != "Polygon" or p.area < 4: p = f.g
        A = p.area; c = p.representative_point(); kind = t["building"]
        z = {zones[i].t["landuse"] for i in zt.query(c, "within")}; dc = core.distance(c)
        has_addr = len(at.query(p.buffer(1.5), "intersects")) > 0
        mr = p.minimum_rotated_rectangle; mc = np.asarray(mr.exterior.coords) if mr.geom_type == "Polygon" else np.zeros((5, 2))
        e1, e2 = sorted((math.dist(mc[0], mc[1]), math.dist(mc[1], mc[2]))) if len(mc) > 2 else (1, 1)
        r = lambda k: h01(f.id, k); hood = lambda k: h01(int(c.x // 220), int(c.y // 220), k)
        if kind in ("church", "chapel") or t.get("amenity") == "place_of_worship": use = "church"
        elif kind in SMALL: use = "shed"
        elif kind == "slurry_tank" or t.get("man_made") in ("storage_tank", "silo"): use = "tank"
        elif kind in HOUSE: use = "house"
        elif kind == "terrace": use = "terrace"
        elif kind == "apartments": use = "apartments"
        elif kind in HALL or t.get("shop") in ("mall", "supermarket"): use = "hall"
        elif kind in ("school", "kindergarten", "college", "public", "hotel", "train_station"): use = "civic"
        elif A < 48 and not has_addr or A < 22: use = "shed"
        elif dc < 60 and has_addr: use = "town"
        elif z & {"farmyard", "farmland"} or not z and dc > 1500: use = "barn" if A > 260 or not has_addr else "farmhouse"
        elif z & {"industrial", "commercial", "retail"}: use = "hall" if A > 160 else "civic"
        elif has_addr and A < 330: use = "house"
        elif has_addr and 8 <= e1 <= 15 and e2 > 22: use = "apartments"
        elif A < 90: use = "shed"
        else: use = "civic" if A > 200 else "house"

        era = hood("era"); fl, eave, roof, pitch, wall, rmat = 1, 2.6, "gable", 25, "brick_yellow", "eternit"
        if use == "house":
            if era < .3 or dc < 700 and era < .75:   # murstensvilla ca. 1900-1940
                fl = 1; eave = 3.2 + .4 * r("e"); pitch = 45 + 5 * r("p"); wall = ["brick_red", "brick_red", "plaster_white", "brick_yellow", "plaster_yellow"][int(r("w") * 5)]; rmat = "tile_red" if r("r") < .8 else "tile_black"
                if A < 110 and r("2") < .3: fl, eave, pitch = 2, 5.6, 30
            elif era < .85:                         # parcelhus 1960-80
                eave = 2.45 + .15 * r("e"); pitch = [18, 22, 25, 30][int(r("p") * 4)]; wall = ["brick_yellow", "brick_red", "brick_yellow", "brick_brown", "plaster_white"][int(r("w") * 5)]; rmat = ["eternit", "eternit", "tile_black", "tile_red"][int(r("r") * 4)]
                if r("f") < .12: roof = "flat"; eave = 2.9
            else:                                   # nyere typehus
                eave = 2.6; pitch = 25; wall = ["plaster_white", "brick_dark", "brick_yellow", "brick_red"][int(r("w") * 4)]; rmat = "tile_black" if r("r") < .7 else "eternit"
                if r("f") < .25: roof, eave = "flat", 3.1
            if kind == "allotment_house": eave, pitch, wall, rmat = 2.2, 20, "wood", "felt"
        elif use == "terrace": fl = 1 if hood("tf") < .6 else 2; eave = 2.6 * fl + .2; pitch = 25; wall = ["brick_yellow", "brick_red", "brick_brown"][int(hood("tw") * 3)]; rmat = "eternit" if hood("tr") < .6 else "tile_red"
        elif use == "town": fl = 2 + (r("fl") < .45) + (A > 500 and r("f2") < .4); eave = 3.1 * fl + .3; pitch = 45; wall = ["plaster_white", "plaster_yellow", "brick_red", "plaster_red", "brick_yellow", "brick_red", "plaster_grey"][int(r("w") * 7)]; rmat = "tile_red" if r("r") < .8 else "tile_black"
        elif use == "apartments": fl = 3 if hood("af") < .7 else 2; eave = 2.85 * fl + .7; roof = "gable" if hood("ar") < .6 else "flat"; pitch = 30; wall = ["brick_red", "brick_yellow", "concrete"][int(hood("aw") * 3)]; rmat = "tile_red"
        elif use == "hall": eave = 5 + 3.5 * min(1, A / 4000) + r("e"); roof, wall, rmat = "flat", ["metal_grey", "metal_white", "brick_yellow", "concrete", "metal_blue"][int(r("w") * 5)], "felt"
        elif use == "civic": fl = 1 + (A > 900 and r("fl") < .4); eave = 3.4 * fl + .3; roof, wall, rmat = "flat", ["brick_yellow", "brick_red", "brick_brown"][int(r("w") * 3)], "felt"
        elif use == "farmhouse": eave = 2.7; pitch = 45; wall = ["plaster_white", "plaster_yellow", "brick_red"][int(r("w") * 3)]; rmat = ["tile_red", "eternit", "thatch"][int(r("r") * 3)]
        elif use == "barn": eave = 3.2 + 1.6 * min(1, A / 900); pitch = 22 if A > 400 else 40; wall = ["brick_red", "plaster_white", "metal_grey"][int(r("w") * 3)] if A < 700 else "metal_grey"; rmat = "eternit"
        elif use == "church": eave, pitch, rmat = (6.5, 50, "tile_red") if A < 700 else (11, 52, "tile_red"); wall = "plaster_white" if dc > 1200 else "brick_red"
        elif use == "shed": eave, pitch = 2.2 + .2 * r("e"), 18; roof = "gable" if r("rf") < .45 and A > 9 else "flat"; wall = ["wood", "wood_black", "brick_yellow", "brick_red"][int(r("w") * 4)]; rmat = "felt"
        elif use == "tank": eave, roof, wall, rmat = 4, "flat", "concrete", "concrete"
        if kind == "greenhouse": wall, rmat = "glass", "glass"
        hs = ss = "inferred"
        if num(t.get("building:levels")): fl = max(1, int(num(t["building:levels"]))); eave = 3 * fl + .2; hs = "osm"
        if num(t.get("height")) and num(t["height"]) > 2: eave = max(2.2, num(t["height"]) - (e1 / 2 * math.tan(math.radians(pitch)) if roof == "gable" else 0)); hs = "osm"
        rs = t.get("roof:shape")
        if rs in ("flat", "gabled", "hipped"): roof = {"gabled": "gable", "hipped": "hip"}.get(rs, rs); ss = "osm"
        rects = roof_rects(p) if roof in ("gable", "hip") else None
        if roof != "flat" and (rects is None or max(q[3] for q in rects) > (14 if use == "barn" else 9)):
            roof, rects = "flat", None; rmat = "felt" if rmat != "glass" else rmat
        inset = tower = None
        if use == "church" and len(mc) > 2 and A > 90:  # nave gable along the long axis, tower at the west end
            i = 0 if math.dist(mc[0], mc[1]) >= math.dist(mc[1], mc[2]) else 1; d = mc[i + 1] - mc[i]; ang = math.atan2(d[1], d[0]); m = mr.centroid
            hl, hw = e2 / 2, min(e1 / 2, A / e2 / 2 * 1.08); roof, rmat, rects = "gable", "tile_red", [(m.x, m.y, hl, hw, ang)]
            s = -1 if math.cos(ang) > 0 else 1; th = min(4.5, max(2.6, hw * .62)); q = hl - th
            tower = [m.x + s * q * math.cos(ang), m.y + s * q * math.sin(ang), th, ang, round(eave * (2.3 if A > 700 else 2.0), 1)]
        elif roof == "flat" and (dc < 260 and use in ("town", "civic", "apartments", "house", "hall") and A < 6000 or use in ("house", "farmhouse", "town") and pitch >= 40) and rs != "flat":
            # complex old-town block: sloped tile skirt up to a flat top
            ins = p.buffer(-min(4.2, .42 * e1), join_style="mitre", mitre_limit=2)
            parts = [ins] if ins.geom_type == "Polygon" else list(getattr(ins, "geoms", []))
            if use in ("hall", "civic", "house") and dc < 260: use = "town"; fl = max(2, 2 + (r("fl") < .45)); eave = 3.1 * fl + .3; pitch = 45; wall = ["plaster_white", "plaster_yellow", "brick_red", "plaster_red", "brick_yellow", "brick_red", "plaster_grey"][int(r("w") * 7)]
            roof, rmat = "skirt", "tile_red" if r("r") < .8 else "tile_black"; inset = [q for q in parts if q.area > 1]
        if str(f.id) in SEEN: wall, ss = SEEN[str(f.id)], "photo"
        out.append(dict(id=f.id, use=use, name=t.get("name", ""), p=p, fl=fl, eave=round(eave, 2), roof=roof, pitch=round(pitch, 1), wall=wall, rmat=rmat,
                        rects=rects, inset=inset, tower=tower, seed=int(r("seed") * 2 ** 31), open=kind in ("roof", "carport"), addr=has_addr, src=dict(footprint="osm", height=hs, style=ss)))
    return out
