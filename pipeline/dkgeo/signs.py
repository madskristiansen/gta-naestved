"""Direction signs of whole countries: exits of motorways, tables before junctions, and the signs where a town begins.

    python -m dkgeo.signs denmark dk --to ../data/signs            # country file or files, a+b+c (data/cache/pbf), country, where to

They are worked out for a country at a time and kept apart from the blocks of the map, because a sign 1500 m before an exit has to know what
lies beyond the edge of any piece of map. What is written here is only what a sign says and where; how it looks in which country is decided by
the game (DkSigns.cpp). Files: squares of 50 x 50 km, "DKS1" + length + gzip of {"s": list of}, each
[E, N, direction of travel (degrees, anticlockwise from east), kind, country, number, name, rows, metres], a row being [arrow, [routes], [places], motorway].
Kinds: 0 at an exit, 1 before it, 2 a table before a junction, 3 where a town begins. E, N is the edge of the road, on the side the sign stands."""
import argparse, gzip, hashlib, heapq, json, math, struct, time
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np
from shapely.geometry import LineString
from . import atlas as A, roads as R

BIG = ("motorway", "trunk", "primary", "secondary", "tertiary"); SQUARE = 50000
LEFT = {"gb", "ie", "mt", "cy", "im", "je", "gg"}                                    # drive on the left
REACH = {"city": (60000, 9), "town": (32000, 3), "village": (9000, 1)}   # how far away a place is still named, and what it weighs against a nearer one


class Net:
    """The larger roads of a country, cut wherever two of them meet."""
    def __init__(s, name):
        import osmium
        ways, use, seen = [], Counter(), set(); s.at = {}; s.junction = {}; s.place = []; s.limit = {}; s.on = {}
        for o in (o for f in name.split("+") for o in osmium.FileProcessor(str(A.PBF / f"{f}.osm.pbf"), osmium.osm.NODE).with_filter(osmium.filter.KeyFilter("place", "highway", "traffic_sign"))):
            if o.id in seen: continue   # on the border of two parts it is in both
            seen.add(o.id); t = o.tags; p = (o.location.lon, o.location.lat)
            if t.get("place") in REACH and "name" in t: s.place.append((t["name"], t["place"], p))
            if t.get("highway") == "motorway_junction": s.junction[o.id] = (t.get("ref", ""), t.get("name", ""))
            if "name" in t and any(v == "city_limit" or v.startswith(("DK:E55", "DE:310", "PL:E-17a", "PL:D-42", "UA:5.45", "UA:5.49")) for v in t.get("traffic_sign", "").replace(";", ",").split(",")): s.limit[o.id] = (t["name"], p, t.get("traffic_sign:direction") or t.get("direction"))
        seen = set()
        for w in (w for f in name.split("+") for w in A.files(f, osmium.osm.WAY, "highway")):
            if w.id in seen: continue
            t = w.tags; h = t["highway"]
            if h not in R.CLASSES or not R.CLASSES[h][3]: continue
            ids = [n.ref for n in w.nodes]; big = h.replace("_link", "") in BIG and t.get("access") not in ("no", "private"); hit = s.limit.keys() & set(ids) if s.limit else ()
            if not big and not hit: continue
            ll = A.coords(w)
            if len(ll) != len(ids) or len(ids) < 2: continue
            xy = A.en(ll); tt = {k: t[k] for k in ("highway", "name", "ref", "oneway", "junction", "destination", "destination:ref", "maxspeed", "lanes", "width") if k in t}
            seen.add(w.id)
            for i in hit: s.on.setdefault(i, (tt, xy, ids.index(i)))
            if big: ways.append((tt, ids, xy)); use.update(ids); use.update((ids[0], ids[-1]))
        s.place = [(n, k, A.en(np.array([p]))[0]) for n, k, p in s.place]; s.limit = {i: (n, A.en(np.array([p]))[0], d) for i, (n, p, d) in s.limit.items()}
        s.E, s.out, s.into = [], defaultdict(list), defaultdict(list)   # edges run the way they may be driven: a road both ways is two
        for t, ids, xy in ways:
            d = 1 if t.get("oneway") == "yes" or t.get("junction") in ("roundabout", "circular") or t["highway"].startswith("motorway") and t.get("oneway") != "no" else -1 if t.get("oneway") == "-1" else 0; v = (R.num(t.get("maxspeed")) or R.CLASSES[t["highway"]][1]) / 3.6; a = 0
            for b in range(1, len(ids)):
                if b < len(ids) - 1 and use[ids[b]] < 2: continue
                g = xy[a:b + 1]; L = float(np.hypot(*np.diff(g, axis=0).T).sum())
                for f in ((1, -1) if d == 0 else (d,)):
                    i = len(s.E); u, w = (ids[a], ids[b]) if f > 0 else (ids[b], ids[a]); s.E.append((u, w, t, g[::f], L, L / v)); s.out[u].append(i); s.into[w].append(i); s.at[u], s.at[w] = s.E[-1][3][0], s.E[-1][3][-1]
                a = b

    def arms(s, n): return {s.E[i][1] for i in s.out[n]} | {s.E[i][0] for i in s.into[n]}

    def back(s, i, m):
        """The place m metres before the end of edge i, along the road that leads there: (point, direction, tags, how far it is), or nothing where the road comes from more than one side."""
        far = 0
        while True:
            u, w, t, g, L, _ = s.E[i]
            if far + L >= m:
                d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(g, axis=0).T))]); q = L - (m - far); p = np.array([np.interp(q, d, g[:, k]) for k in (0, 1)]); a = np.array([np.interp(max(0, q - 4), d, g[:, k]) for k in (0, 1)]); b = np.array([np.interp(min(L, q + 4), d, g[:, k]) for k in (0, 1)])
                return p, (b - a) / max(1e-6, math.dist(a, b)), t, m
            far += L; h = t["highway"]; c = [j for j in s.into[u] if s.E[j][0] != w and (s.E[j][2]["highway"] == h or not h.startswith("motorway"))]
            if len(c) != 1 or far > 4000 or not h.startswith("motorway") and len(s.arms(u)) > 2: return None
            i = c[0]

    def lead(s):
        """From every junction near a place, the road to take there: {node: {edge: [(metres, weight, name)]}}."""
        keys = [n for n in s.at if any(not s.E[i][2]["highway"].startswith("motorway") for i in s.out[n] + s.into[n])]; from scipy.spatial import cKDTree
        tree = cKDTree(np.array([s.at[k] for k in keys])); s.to = defaultdict(dict)
        for k, (name, kind, p) in enumerate(s.place):
            d, j = tree.query(p)
            if d > 2500: continue
            reach, w = REACH[kind]; H = [(0., 0., keys[j], -1)]; done = set(); top = reach / 13
            while H:
                c, m, n, e = heapq.heappop(H)
                if n in done: continue
                done.add(n)
                if e >= 0: s.to[n][k] = (e, m)
                if m > reach or c > top * 2: continue
                for i in s.into[n]:
                    if s.E[i][0] not in done: heapq.heappush(H, (c + s.E[i][5], m + s.E[i][4], s.E[i][0], i))


def pick(C, s, n=2):
    """Of the places one reaches that way: the one that matters most, and the nearest. The farthest is on top."""
    if not C: return []
    q = {s.place[k][0]: (m, k) for m, k in sorted(C, reverse=True)}; C = sorted(q.values()); near = C[0]; big = min(C, key=lambda c: (c[0] + 1500) / REACH[s.place[c[1]][1]][1]); r = {c[1]: c[0] for c in ([big, near] if n > 1 else [big])}
    return [s.place[k][0] for k, _ in sorted(r.items(), key=lambda x: -x[1])]


WARN = {"dk": (500, 1500), "fr": (1000, 2000)}   # how far before an exit it is announced; elsewhere 500 and 1000 m
SHOWN = {"de": ("A", "B", "E")}                    # road numbers that are on signs; elsewhere all


def split(v):
    o = []
    for x in (v or "").split(";"):
        x = x.strip()
        if x.startswith("-") and o: o[-1] += x   # "Pinneberg;-Mitte" is one name on two lines
        elif x: o.append(x)
    return o


def refs(v, land): return [x for x in dict.fromkeys(y.strip() for y in (v or "").replace(",", ";").split(";")) if x and (land not in SHOWN or x.startswith(SHOWN[land]))]


def exits(s, land, put):
    seen = set()
    for i, (u, w, t, g, L, _) in enumerate(s.E):
        if t["highway"] != "motorway_link" or u in seen: continue
        main = [j for j in s.into[u] if s.E[j][2]["highway"] == "motorway"]
        if not main or not any(s.E[j][2]["highway"] == "motorway" for j in s.out[u]): continue
        seen.add(u); num, name = s.junction.get(u, ("", "")); to, ref = split(t.get("destination")), refs(t.get("destination:ref"), land); e = i; far = 0; met = {u}
        while far < 3000 and s.E[e][1] not in met:   # to the end of the ramp, or until it says where it leads
            q = s.E[e]; met.add(q[1]); far += q[4]; to = to or split(q[2].get("destination")); ref = ref or refs(q[2].get("destination:ref"), land); nx = [j for j in s.out[q[1]] if s.E[j][1] != q[0]]; ln = [j for j in nx if s.E[j][2]["highway"] == "motorway_link"]
            if to or not ln: break
            e = ln[0]
        end = s.E[e][1]; way = [j for j in s.out[end] if not s.E[j][2]["highway"].startswith("motorway")]
        if not to: to = pick([(m, k) for k, (j, m) in s.to.get(end, {}).items() if not s.E[j][2]["highway"].startswith("motorway") and s.E[j][1] != s.E[e][0]], s, 2)
        if not ref and way: ref = list(dict.fromkeys(x for j in way for x in refs(s.E[j][2].get("ref"), land)))[:2]
        if not to and not name: continue
        fast = all(s.E[j][2]["highway"] == "motorway" for j in s.out[end]) if s.out[end] else False; rows = [["r", ref[:3], (to or [name])[:4], int(fast)]]
        for m in (12, *WARN.get(land, (500, 1000))):
            if b := s.back(main[0], m): put(b, 0 if m == 12 else 1, num, name, rows, 0 if m == 12 else m)


def tables(s, land, put):
    """One sign before every junction of larger roads, for each road that leads into it. What lies close together, or in a roundabout, is one junction."""
    up, L_ = {}, []
    def root(n):
        while up.get(n, n) != n: n = up[n]
        return n
    for u, w, t, g, L, _ in s.E:
        if t.get("junction") in ("roundabout", "circular") or L < 32 and len(s.arms(u)) > 2 and len(s.arms(w)) > 2: up[root(u)] = root(w)
    group = defaultdict(list)
    for n in s.at: group[root(n)].append(n)
    for c, N in group.items():
        if len(N) == 1 and len(s.arms(c)) < 3: continue
        N = set(N); ins = [i for n in N for i in s.into[n] if s.E[i][0] not in N]; outs = [i for n in N for i in s.out[n] if s.E[i][1] not in N]; cl = {s.E[i][2]["highway"].replace("_link", "") for i in ins + outs}
        if not cl & {"trunk", "primary", "secondary"} or len(outs) < 2: continue
        for i in ins:
            u, w, t, g, L, _ = s.E[i]
            if t["highway"] == "motorway" or L < 45: continue
            b = s.back(i, min(90 if L > 150 else .6 * L, L - 5)); d = np.array(g[-1] - g[max(0, len(g) - 2)]); d = d / max(1e-6, math.hypot(*d)); by = defaultdict(list)
            if not b: continue
            for k, (e, m) in s.to.get(w, {}).items():
                n = w; hop = 0
                while e is not None and s.E[e][1] in N and hop < 40: n = s.E[e][1]; e = s.to[n].get(k, (None, 0))[0]; hop += 1
                if e is not None and e in outs and s.E[e][1] != u: by[e].append((m, k))
            rows = []
            for e, C in by.items():
                q = s.E[e]; x = q[3]; r = np.interp([min(25, q[4])], np.concatenate([[0], np.cumsum(np.hypot(*np.diff(x, axis=0).T))]), np.arange(len(x)))[0]; j = min(int(r), len(x) - 2); o = x[j] + (x[j + 1] - x[j]) * (r - j) - g[-1]; a = math.degrees(math.atan2(d[0] * o[1] - d[1] * o[0], d @ o)); to = pick(C, s, 2)
                rows.append([abs(a), "u" if abs(a) < 38 else "l" if a > 0 else "r", refs(q[2].get("destination:ref") or q[2].get("ref"), land)[:2], to, int(q[2]["highway"].startswith("motorway"))])
            one = {}
            for r in sorted(rows, key=lambda r: r[0]):   # the straightest is straight on; two the same way share a panel
                o = one.setdefault((r[1], r[4]), [r[1], [], [], r[4]]); o[1] += [x for x in r[2] if x not in o[1]]; o[2] += [x for x in r[3] if x not in o[2]]
            rows = [[a, f[:2], p[:3], m] for a, f, p, m in sorted(one.values(), key=lambda r: "ulr".index(r[0]))]
            if rows and (len(rows) > 1 or rows[0][0] != "u"): L_.append((b, rows))
    cell = defaultdict(list)   # one after another along the same road: the fullest stays
    for b, rows in sorted(L_, key=lambda x: (-len(x[1]), -sum(len(r[2]) for r in x[1]), x[0][0][0])):
        x, y = b[0]; i, j = int(x // 160), int(y // 160)
        if any(math.dist(b[0], q) < 160 and v @ b[1] > .6 for a in (-1, 0, 1) for c in (-1, 0, 1) for q, v in cell[i + a, j + c]): continue
        cell[i, j].append((b[0], b[1])); put(b, 2, "", "", rows, round(b[3]))


def towns(s, put):
    from scipy.spatial import cKDTree
    have = []; E = [e for e in s.E]; P = np.concatenate([e[3] for e in E]); K = np.concatenate([np.full(len(e[3]), i) for i, e in enumerate(E)]); tree = cKDTree(P); where = defaultdict(list)
    for n, k, p in s.place: where[n].append(p)
    for i, (name, p, way) in s.limit.items():
        if i in s.on: t, g, j = s.on[i]; a, b = g[max(0, j - 1)], g[min(len(g) - 1, j + 1)]; o = g[j]
        else:
            d, j = tree.query(p)
            if d > 60: continue
            t, g = E[K[j]][2], E[K[j]][3]; q = int(np.argmin(np.hypot(*(g - P[j]).T))); a, b = g[max(0, q - 1)], g[min(len(g) - 1, q + 1)]; v = (b - a) / max(1e-6, math.dist(a, b)); o = a + v * ((p - a) @ v)
            if math.dist(o, p) > 14: continue
        v = (b - a) / max(1e-6, math.dist(a, b)); c = min(where.get(name, []), key=lambda c: math.dist(c, p), default=None)
        if c is not None and 60 < math.dist(c, p) < 9000 and abs((c - p) @ v) > 40: f = 1 if (c - p) @ v > 0 else -1
        elif i in s.on and way in ("forward", "backward"): f = 1 if way == "forward" else -1
        else: continue
        if any(n == name and math.dist(q, o) < 45 for n, q in have): continue
        have.append((name, o)); put((o, v * f, t, 0), 3, "", name, [], 0)


OWN = dict(dk="Danmark", de="Deutschland", pl="Polska", ua="Україна", fr="France", es="España", se="Sverige", fi="Suomi", nl="Nederland", be="België", lu="Luxembourg", at="Österreich", it="Italia", cz="Česko", sk="Slovensko", hu="Magyarország", si="Slovenija", hr="Hrvatska", ro="România", bg="България", gr="Ελλάδα", pt="Portugal", lt="Lietuva", lv="Latvija", ee="Eesti", ie="Éire", no="Norge", ch="Schweiz", gb="United Kingdom", md="Moldova", rs="Srbija")
UNION = set("dk de pl fr es se fi nl be lu at it cz sk hu si hr ro bg gr pt lt lv ee ie".split())


def entries(s, land, outline, put):
    """The country's own sign where a road comes in over the border. Written as a town's, with 'eu' for a country where members of the union have the ring of stars: games from before 35 show it as a plain board."""
    import shapely; from shapely.geometry import shape
    g = next((shape(f["geometry"]) for f in json.loads(Path(outline).read_text("utf-8"))["features"] if f["properties"]["ISO_A2"].lower() == land), None)
    if g is None or land not in OWN: return
    g = shapely.transform(g, A.en); shapely.prepare(g); ends = np.array([e[3][[0, -1]] for e in s.E]); a = shapely.contains_xy(g, ends[:, 0]); b = shapely.contains_xy(g, ends[:, 1]); have = []
    for i in np.flatnonzero(~a & b):
        t, q = s.E[i][2], s.E[i][3]; d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(q, axis=0).T))]); m = np.arange(0, d[-1], 2.); p = np.column_stack([np.interp(m, d, q[:, k]) for k in (0, 1)]); k = min(int(np.argmax(shapely.contains_xy(g, p))) + 4, len(p) - 1)
        if k < 1: continue
        v = p[k] - p[k - 1]; v = v / max(1e-6, np.hypot(*v))
        if any(math.dist(p[k], o) < 45 and v @ w > 0 for o, w in have): continue
        have.append((p[k], v)); put((p[k], v, t, 0), 3, "", OWN[land], [], 1, "eu" if land in UNION else land)
    A.say(len(have), "roads into", land)


def make(name, land, to, sail=(), wet=(), outline=None):
    t0 = time.time(); s = Net(name); A.say(name, len(s.E), "edges,", len(s.junction), "exits,", len(s.place), "places,", len(s.limit), "town limits", f"{time.time() - t0:.0f} s"); s.lead(); out = defaultdict(list); n = Counter(); side = -1 if land in LEFT else 1

    def put(b, kind, num, nm, rows, m, style=None):
        p, d, t, _ = b; w = R.width(t) / 2; x, y = p[0] + d[1] * w * side, p[1] - d[0] * w * side; n[kind] += 1
        out[int(x // SQUARE), int(y // SQUARE)].append([round(float(x), 1), round(float(y), 1), round(math.degrees(math.atan2(d[1], d[0])), 1), kind, style or land, num, nm, rows, m])
    exits(s, land, put); tables(s, land, put); towns(s, put); outline and entries(s, land, outline, put); sea = defaultdict(list); to = Path(to); to.mkdir(parents=True, exist_ok=True); L = {}
    for f in sail:
        q = LineString(f["p"]).segmentize(5000).coords
        for k in {(int(x // SQUARE), int(y // SQUARE)) for x, y in q}: sea[k].append(f)
    bath = defaultdict(list)
    for w in wet: bath[int(w["p"][0][0] // SQUARE), int(w["p"][0][1] // SQUARE)].append(w)
    for x, y in sorted(out.keys() | sea.keys() | bath.keys()):
        v = out.get((x, y), []); z = gzip.compress(json.dumps(dict(s=v, **({"f": sea[x, y]} if (x, y) in sea else {}), **({"w": bath[x, y]} if (x, y) in bath else {})), ensure_ascii=False, separators=(",", ":")).encode(), 9, mtime=0); q = b"DKS1" + struct.pack("<I", len(z)) + z; f = f"32_{x}_{y}_{land}.dkb"; (to / f).write_bytes(q); L[f"{x}_{y}_{land}"] = [len(q), hashlib.sha1(q).hexdigest()]
    (to / f"{land}.json").write_text(json.dumps(L), "utf-8"); A.say("signs", dict(n), len(L), "files,", sum(v[0] for v in L.values()) // 1024, "KB", f"{time.time() - t0:.0f} s"); return out


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("name"); ap.add_argument("land"); ap.add_argument("--to", required=True); ap.add_argument("--ferries", help="extracts to look for car ferries in, a+b"); ap.add_argument("--outline", help="osm_borders.json, for the signs at the border"); ap.add_argument("--list", default=str(A.ROOT / "release/atlas.json")); a = ap.parse_args()
    from . import ferries as F
    B = {tuple(map(int, k.split("/")[1].split("_"))) for k in json.load(open(a.list, encoding="utf8"))["blocks"]} if a.ferries else None; make(a.name, a.land, a.to, F.read(a.ferries.split("+"), B) if a.ferries else (), F.aqua(a.name.split("+")), a.outline)
