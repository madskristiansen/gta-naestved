"""Things that lie on the bottom -> data/world/regions/<region>/finds.json.gz. Places come from the water in the finished tiles and from the bridges in OpenStreetMap; what lies there is invented.
Run: .venv/Scripts/python.exe finds.py [region]"""
import sys, json, gzip, struct, zlib, numpy as np
from pathlib import Path
from scipy import ndimage as ndi
from shapely import STRtree
sys.path.insert(0, str(Path(__file__).resolve().parent)); from dkgeo import features, fetch; from dkgeo.region import Region
W = Path(__file__).resolve().parent.parent / "data/world"; name = sys.argv[1] if len(sys.argv) > 1 else "sydsj"; reg = Region.load(name); rng = np.random.default_rng(1961)
x0, y0 = int(reg.e0), int(reg.n0); wet = np.zeros((int(reg.n1 - y0) // 2 + 1, int(reg.e1 - x0) // 2 + 1), bool)
for f in (W / "tiles").glob("*.dkt"):
    tx, ty = map(int, f.stem.split("_")); i, j = (tx * 500 - x0) // 2, (ty * 500 - y0) // 2; raw = zlib.decompress(f.read_bytes()[4:]); o = 8
    if i < 0 or j < 0 or i + 251 > wet.shape[1] or j + 251 > wet.shape[0]: continue
    for _ in range(struct.unpack_from("<I", raw, 4)[0]):
        l, = struct.unpack_from("<I", raw, o + 4)
        if raw[o:o + 4] == b"CLS ": n, = struct.unpack_from("<I", raw, o + 8); wet[j:j + n, i:i + n] |= (np.frombuffer(raw, np.uint8, n * n, o + 12).reshape(n, n) & 63) == 11
        o += 8 + l
d = ndi.distance_transform_edt(wet) * 2; at = lambda e, n: d[int((n - y0) / 2), int((e - x0) / 2)]
F = features.parse(fetch.load_osm(reg)); wat = [f.g for f in F if f.kind == "area" and (f.t.get("natural") == "water" or f.t.get("waterway") in ("riverbank", "dock"))]; T = STRtree(wat); B = []
for f in F:
    if f.kind == "line" and "highway" in f.t and f.t.get("bridge") not in (None, "no"):
        c = [f.g.intersection(wat[i]) for i in T.query(f.g)]; c = max(c, key=lambda g: g.length, default=None)
        if c is not None and c.length > 12: p = c.interpolate(.5, normalized=True) if c.geom_type == "LineString" else c.centroid; B.append((f, p.x, p.y, c.length))
O = []; put = lambda k, e, n: O.append(dict(k=k, e=round(e, 1), n=round(n, 1), a=int(rng.integers(360))))
# the bridge that carries the main road over the canal to the sea: the largest road, then the longest way over water
big = max(B, key=lambda b: (b[0].t["highway"] == "primary", b[3])); put("ring", big[1] + 3, big[2] - 4); print("ring under", big[0].t.get("name"), O[-1])
low = sorted((b for b in B if b[0].t["highway"] in ("path", "footway", "cycleway") and at(b[1], b[2]) > 3 and np.hypot(b[1] - big[1], b[2] - big[2]) > 60), key=lambda b: -b[3])
for b in low[:4]: put("bike", b[1] + 3, b[2] + 2); print("bike by", b[0].t.get("name"), O[-1])
J, I = np.nonzero(d > 9); E, N = x0 + I * 2., y0 + J * 2.; town = np.hypot(E - big[1], N - big[2]) < 1900
def spread(ks, m, gap):
    c = np.nonzero(m)[0]
    for k in ks:
        for _ in range(400):
            i = rng.choice(c)
            if all(np.hypot(E[i] - q["e"], N[i] - q["n"]) > gap for q in O): put(k, E[i], N[i]); break
spread(["safe", "cart", "cone", "phone", "teeth", "boot", "letter", "watch", "anchor", "sign"] + ["bottle"] * 8, town, 55); spread(["cannon", "coins", "anchor", "letter2", "gnome", "bottle", "bottle", "bottle", "cone", "boot"], ~town, 160)
out = W / "regions" / name / "finds.json.gz"
with gzip.GzipFile(out, "wb", mtime=0) as f: f.write(json.dumps(dict(finds=O)).encode())
print(len(O), "things"); assert all(at(q["e"], q["n"]) > 1 for q in O)
