"""Do the roads meet the decks? For every road on a long bridge or in a tunnel: the height of its ends against the ground there.
    python -m dkgeo.check_decks [zone/x_y ...]"""
import gzip, json, math, struct, sys, zlib
import numpy as np
from .region import DATA
O = DATA / "atlas"; TILES = {}

def head(p): b = p.read_bytes(); n = struct.unpack("<I", b[4:8])[0]; return json.loads(gzip.decompress(b[8:8 + n])), b[8 + n:]

def ground(z, e, n):
    k = (int(e // 500), int(n // 500))
    if k not in TILES:
        p = O / str(z) / f"{k[0] // 10}_{k[1] // 10}.dkb"; TILES[k] = None
        if p.exists():
            H, b = head(p); t = H["tiles"].get(f"{k[0]}_{k[1]}")
            if t:
                r = zlib.decompress(b[t[0] + 4:t[0] + t[1]]); q = 8
                for _ in range(struct.unpack("<I", r[4:8])[0]):
                    L = struct.unpack("<I", r[q + 4:q + 8])[0]
                    if r[q:q + 4] == b"HGD ":
                        d = r[q + 8:q + 8 + L]; N, base, sc = struct.unpack("<Iff", d[:12]); a = np.frombuffer(d[12:], np.uint8).reshape(2, -1); u = a[0].astype(np.int64) | a[1].astype(np.int64) << 8; u = (u >> 1) ^ -(u & 1); TILES[k] = base + (np.cumsum(np.cumsum(u.reshape(N, N), 0), 1) & 65535) * sc
                    q += 8 + L
    h = TILES[k]
    if h is None: return None
    s = 500 / (len(h) - 1); return float(h[min(len(h) - 1, round((n - k[1] * 500) / s)), min(len(h) - 1, round((e - k[0] * 500) / s))])

def main():
    bad = []; n = 0; P = [O / f"{a}.dkb" for a in sys.argv[1:]] or sorted(O.glob("*/*.dkb")); ends = {}
    for p in P:
        H, b = head(p); o, l = H["nav"]; N = json.loads(gzip.decompress(b[o:o + l]))
        for e in N["edges"]:
            for i, j in ((0, 1), (-1, -2)): ends.setdefault(tuple(round(v) for v in e["p"][i]), []).append((bool(e.get("dz")), p.parent.name, e, i, j))
    for at, L in ends.items():
        if all(x[0] or x[2]["c"] in ("steps", "footway", "path", "cycleway") for x in L): continue   # deck to deck
        for dz, z, e, i, j in L:
            if not dz: continue
            a, b_ = e["p"][i], e["p"][j]; d = math.dist(a, b_) or 1; q = (a[0] + (a[0] - b_[0]) / d * 6, a[1] + (a[1] - b_[1]) / d * 6); g = ground(int(z), *q); n += 1
            if g is not None and abs(g - e["dz"][i][1]) > 1.2: bad.append((round(e["dz"][i][1] - g, 1), z, at, e["c"], e.get("n"), "tunnel" if e.get("t") else "bridge"))
    print(n, "ends,", len(bad), "do not meet"); [print(*x) for x in sorted(bad, key=lambda x: -abs(x[0]))[:40]]

if __name__ == "__main__": main()
