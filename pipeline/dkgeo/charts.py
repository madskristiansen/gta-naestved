"""The pictures of the map the player opens with M: sea, land, woods, fields, towns, houses, streets. Made from the finished blocks, so they
show what is there to drive in, at five levels, each a fifth as fine as the one before:
    c0 5 km, 5 m a point (one for each block)   c1 25 km, 25 m   c2 125 km, 125 m   c3 625 km, 625 m   c4 all of it, 2.5 km
Where there are no blocks: land and sea as Natural Earth (public domain) has them. A picture file is "DKC1", length, gzipped json, png; the json
says which finer pictures lie in it, and their checksums, so a list of the coarsest one alone vouches for all. They end in .dkb and lie among the blocks.

    python -m dkgeo.charts --from data/atlas --to <folder of the web server> --work data/charts --home data/world --workers 16
makes what is new; the entry for the list is work/chart.json (release/host.py puts it in). Home: the map that comes with the game is not in the blocks.
"""
import argparse, gzip, hashlib, io, json, math, struct, zlib
from collections import defaultdict
from multiprocessing import Pool
from pathlib import Path
import numpy as np, shapely, shapely.geometry
from PIL import Image, ImageDraw
from . import atlas as A, fetch, raster as T, region as RG

N, F, STEP = 1000, 5, [5000 * 5 ** z for z in range(4)]; TOP = (-2500000, 3750000, 2500, 1750, 2500)   # corner, points, metres a point
LOOK = 1   # one higher when the pictures are to look otherwise
SEA, LAND, HOUSE, MINOR, STREET, MAJOR, WAY, LINE = (58, 96, 126), (104, 118, 82), (150, 140, 128), (128, 124, 116), (196, 194, 186), (226, 200, 128), (222, 164, 84), (190, 190, 200)
PAL = {T.GRASS: (104, 118, 82), T.LAWN: (112, 128, 88), T.FARMLAND: (134, 130, 88), T.FOREST: (62, 88, 58), T.YARD: (120, 118, 104), T.PAVED: (132, 128, 122), T.GRAVEL: (134, 126, 112), T.SAND: (196, 180, 132), T.DIRT: (128, 114, 90), T.WETLAND: (92, 116, 98), T.MEADOW: (116, 130, 86), T.WATERBED: SEA, T.SCRUB: (84, 104, 66), T.FARMYARD: (126, 116, 96), T.PITCH: (98, 134, 88)}
CROP = ((142, 136, 90), (138, 134, 86), (120, 130, 82), (128, 118, 90), (144, 142, 92), (134, 130, 86), (118, 128, 80), (140, 132, 94))   # fields differ a little, as they do from the air
LUT = np.array([PAL.get(i & 127) or (CROP[(i & 127) - T.CROP0] if T.CROP0 <= i & 127 < T.CROP0 + 8 else LAND) for i in range(256)], np.uint8); G = {}   # 128: something is paved there


def ground(z, x, y, n=N):
    """Land and sea where nothing better is known."""
    m = STEP[z] / n; return back(x * STEP[z], y * STEP[z], n, n, m)


def back(x0, y0, w, h, m):
    if "land" not in G:
        import pyproj
        tf = pyproj.Transformer.from_crs(4326, 32600 + RG.ZONE, always_xy=True); ne = fetch.CACHE / "ne"; clip = shapely.box(-32, 25, 60, 73)
        def read(n):
            out = []
            for f in json.loads((ne / f"{n}.json").read_text("utf-8"))["features"]:
                g = shapely.make_valid(shapely.geometry.shape(f["geometry"])).intersection(clip)
                for p in getattr(g, "geoms", [g]):
                    if not p.is_empty: out += list(getattr(shapely.transform(shapely.segmentize(p, .25), lambda c: np.column_stack(tf.transform(c[:, 0], c[:, 1]))), "geoms", [shapely.transform(shapely.segmentize(p, .25), lambda c: np.column_stack(tf.transform(c[:, 0], c[:, 1])))]))
            return out
        for k, n in (("land", "ne_10m_land"), ("lakes", "ne_10m_lakes"), ("lines", "ne_10m_admin_0_boundary_lines_land")):
            g = read(n); G[k] = (g, shapely.STRtree(g))
    q = shapely.box(x0 - 5 * m, y0 - 5 * m, x0 + (w + 5) * m, y0 + (h + 5) * m); im = Image.new("RGB", (w, h), SEA); d = ImageDraw.Draw(im); px = lambda c: [((a - x0) / m, h - (b - y0) / m) for a, b in np.asarray(c)[:, :2]]
    for k, c in (("land", LAND), ("lakes", SEA)):
        for i in G[k][1].query(q, "intersects"):
            g = shapely.make_valid(G[k][0][i]).intersection(q)
            for p in getattr(g, "geoms", [g]):
                if p.geom_type != "Polygon": continue
                d.polygon(px(p.exterior.coords), fill=c)
                for r in p.interiors: d.polygon(px(r.coords), fill=SEA if k == "land" else LAND)
    return im


def borders(im, x0, y0, m):
    w, h = im.size; q = shapely.box(x0, y0, x0 + w * m, y0 + h * m); d = ImageDraw.Draw(im)
    if "lines" not in G: back(0, 0, 1, 1, 1)
    for i in G["lines"][1].query(q, "intersects"):
        g = G["lines"][0][i].intersection(q)
        for p in getattr(g, "geoms", [g]):
            if p.geom_type == "LineString": d.line([((a - x0) / m, h - (b - y0) / m) for a, b in np.asarray(p.coords)[:, :2]], fill=LINE, width=3)
    return im


def write(to, name, im, kids):
    b = io.BytesIO(); im.quantize(96, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE).save(b, "PNG", optimize=True); h = gzip.compress(json.dumps(dict(kids=kids), separators=(",", ":"), sort_keys=True).encode(), 9, mtime=0)
    r = b"DKC1" + struct.pack("<I", len(h)) + h + b.getvalue(); s = hashlib.sha1(r).hexdigest(); p = to / s[:12] / f"{name}.dkb"
    if not p.exists(): p.parent.mkdir(parents=True, exist_ok=True); t = p.with_suffix(".part"); t.write_bytes(r); t.chmod(0o640); t.replace(p)
    return [len(r), s]


def parts(raw):
    q = 8
    for _ in range(struct.unpack("<I", raw[4:8])[0]): L = struct.unpack("<I", raw[q + 4:q + 8])[0]; yield raw[q:q + 4], raw[q + 8:q + 8 + L]; q += 8 + L


def block(job):
    """The finest picture, drawn at 2.5 m a point first. Gives its entry, and itself a fifth as large."""
    path, home, to, x, y = job; tiles, E = {}, []; S = 2 * N; m = 2.5; im = ground(0, x, y).resize((S, S), Image.Resampling.NEAREST); houses = []; get = lambda b, o, l: json.loads(gzip.decompress(b[o:o + l]))
    if path: b = path.read_bytes(); n = struct.unpack("<I", b[4:8])[0]; H = get(b, 8, n); b = b[8 + n:]; tiles = {k: b[o + 4:o + l] for k, (o, l) in H["tiles"].items()}; E = get(b, *H["nav"])["edges"]
    if home:
        tiles |= {p.stem: p.read_bytes()[4:] for p in home[0]}; X0, Y0 = x * 5000, y * 5000
        if "home" not in G: G["home"] = json.loads(gzip.decompress(home[1].read_bytes()))["edges"]
        E = E + [e for e in G["home"] if any(X0 - 300 < a[0] < X0 + 5300 and Y0 - 300 < a[1] < Y0 + 5300 for a in e["p"])]
    for k, z in tiles.items():
        tx, ty = map(int, k.split("_")); i0, j0 = int((tx * 500 - x * 5000) / m), int((ty * 500 - y * 5000) / m)
        for t, d in parts(zlib.decompress(z)):
            if t == b"CLS ":
                c = np.frombuffer(d[4:], np.uint8).reshape(-1, struct.unpack("<I", d[:4])[0]); s = np.clip(np.rint((np.arange(200) + .5) * m / (500 / (len(c) - 1))).astype(int), 0, len(c) - 1); im.paste(Image.fromarray(LUT[c[np.ix_(s, s)]][::-1]), (i0, S - j0 - 200))
            elif t == b"BLD ":
                for h in json.loads(d): houses.append([(i0 + a[0] / m, S - j0 - a[1] / m) for a in h["ring"]])
    d = ImageDraw.Draw(im)
    for p in houses:
        if len(p) > 2: d.polygon(p, fill=HOUSE)
    rank = lambda c: 4 if c.startswith("motorway") else 3 if c.startswith(("trunk", "primary")) else 2 if c.startswith("secondary") else 1 if c not in ("service", "track") else 0
    line = lambda d, e, f, c, w: d.line([((a[0] - x * 5000) / f, 5000 / f - (a[1] - y * 5000) / f) for a in e["p"]], fill=c, width=w, joint="curve")
    for e in sorted((e for e in E if e["car"] and not e.get("t")), key=lambda e: rank(e["c"])): k = rank(e["c"]); line(d, e, m, (MINOR, STREET, MAJOR, MAJOR, WAY)[k], max((2, 4, 5, 6, 7)[k], round(e["w"] / m)))
    small = im.reduce(10); big = im.reduce(2); d = ImageDraw.Draw(small)
    for e in sorted((e for e in E if e["car"] and rank(e["c"]) > 1), key=lambda e: rank(e["c"])): k = rank(e["c"]); line(d, e, 25, (0, 0, MAJOR, MAJOR, WAY)[k], 1 + (k > 3))
    return f"{x}_{y}", write(to, f"c0_{x}_{y}", big, {}), small.tobytes()


def run(src, to, work, home, workers):
    idx = json.loads((src / "index.json").read_text("utf-8"))["blocks"]; keep = work / "made.json"; old = json.loads(keep.read_text()) if keep.exists() else {}; pics = work / "small"; pics.mkdir(parents=True, exist_ok=True); own = {}; todo = []; near = defaultdict(list); nav = None
    if home:
        nav = max((home / "regions").glob("*/nav.json.gz"), key=lambda p: p.stat().st_size)
        for p in sorted((home / "tiles").glob("*.dkt")): a, b = map(int, p.stem.split("_")); near[f"{a // 10}_{b // 10}"].append(p)
        seal = hashlib.sha1(nav.read_bytes()).hexdigest()
    B = {k.split("/")[1]: v[1] for k, v in idx.items() if int(k.split("/")[0]) == RG.ZONE}
    for xy in sorted(set(B) | set(near)):
        s = f"{LOOK} {B.get(xy)}" + (" " + hashlib.sha1((seal + "".join(f"{p.stem}{p.stat().st_size}" for p in near[xy])).encode()).hexdigest()[:12] if xy in near else "")
        if xy in old and old[xy][0] == s and (pics / f"0_{xy}.rgb").exists(): own[xy] = old[xy]
        else: todo.append((src / str(RG.ZONE) / f"{xy}.dkb" if xy in B else None, (near[xy], nav) if xy in near else None, to, *map(int, xy.split("_")))); own[xy] = [s, None]
    A.say(len(own), "blocks,", len(todo), "new")
    with Pool(workers) as ex:
        for i, (xy, e, small) in enumerate(ex.imap_unordered(block, todo, chunksize=2)):
            own[xy][1] = e; (pics / f"0_{xy}.rgb").write_bytes(small)
            if i % 500 == 499: A.say(i + 1); keep.write_text(json.dumps({k: v for k, v in own.items() if v[1]}))
    keep.write_text(json.dumps(own)); kids = {k: v[1] for k, v in own.items()}; k5 = N // F
    for z in (1, 2, 3):
        up = defaultdict(list)
        for k in kids: x, y = map(int, k.split("_")); up[x // F, y // F].append((x, y, k))
        nxt = {}
        for (x, y), L in sorted(up.items()):
            im = ground(z, x, y)
            for a, b, k in L: im.paste(Image.frombytes("RGB", (k5, k5), (pics / f"{z - 1}_{k}.rgb").read_bytes()), ((a - x * F) * k5, N - (b - y * F + 1) * k5))
            (pics / f"{z}_{x}_{y}.rgb").write_bytes(im.reduce(F).tobytes())
            if z > 1: borders(im, x * STEP[z], y * STEP[z], STEP[z] / N)
            nxt[f"{x}_{y}"] = write(to, f"c{z}_{x}_{y}", im, {k: kids[k] for *_, k in L})
        A.say("level", z, len(nxt)); kids = nxt
    x0, y0, w, h, m = TOP; im = back(x0, y0, w, h, m); s = round(STEP[3] / m)
    for k in kids: x, y = map(int, k.split("_")); im.paste(Image.frombytes("RGB", (k5, k5), (pics / f"3_{k}.rgb").read_bytes()).resize((s, s), Image.Resampling.BOX), (round((x * STEP[3] - x0) / m), h - round(((y + 1) * STEP[3] - y0) / m)))
    e = write(to, "c4_0_0", borders(im, x0, y0, m), kids); e += [e[1][:12], RG.ZONE]; (work / "chart.json").write_text(json.dumps(e)); A.say("chart", e); return e


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--from", dest="src", default="data/atlas"); ap.add_argument("--to", default="data/charts/out"); ap.add_argument("--work", default="data/charts"); ap.add_argument("--home"); ap.add_argument("--workers", type=int, default=8); ap.add_argument("--zone", type=int, default=32); a = ap.parse_args(); RG.ZONE = a.zone; run(Path(a.src), Path(a.to), Path(a.work), Path(a.home) if a.home else None, a.workers)
