"""Decode .dkt tiles independently of the builder; render a top-down image and/or run integrity checks.
  python -m dkgeo.inspect_tiles --center E,N --size 500 --out x.png
  python -m dkgeo.inspect_tiles --check
"""
import argparse, json, struct, zlib
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
import numpy as np
from PIL import Image, ImageDraw
from .region import WORLD, TILE


def read(path):
    b = path.read_bytes(); n, = struct.unpack_from("<I", b); raw = zlib.decompress(b[4:]); assert len(raw) == n and raw[:4] == b"DKT1"
    k, = struct.unpack_from("<I", raw, 4); o = 8; c = {}
    for _ in range(k): tag = raw[o:o + 4].decode().strip(); l, = struct.unpack_from("<I", raw, o + 4); c[tag] = raw[o + 8:o + 8 + l]; o += 8 + l
    assert o == n
    d = {}; q = lambda a: a.astype(float) / 100 - 50
    m, base, sc = struct.unpack_from("<Iff", c["HGT"]); d["hgt"] = np.frombuffer(c["HGT"], "<u2", m * m, 12).reshape(m, m) * sc + base
    d["cls"] = np.frombuffer(c["CLS"], "u1", m * m, 4).reshape(m, m)
    d["srf"] = []; o = 4
    for _ in range(struct.unpack_from("<I", c["SRF"])[0]):
        L, nv, nt, ne = struct.unpack_from("<4I", c["SRF"], o); o += 16
        v = q(np.frombuffer(c["SRF"], "<u2", nv * 2, o).reshape(-1, 2)); o += nv * 4
        t = np.frombuffer(c["SRF"], "<u4", nt * 3, o).reshape(-1, 3); o += nt * 12
        e = q(np.frombuffer(c["SRF"], "<u2", ne * 4, o).reshape(-1, 4)); o += ne * 8; d["srf"].append((L, v, t, e))
    assert o == len(c["SRF"])
    d["wat"] = None
    if "WAT" in c:
        nv, nt = struct.unpack_from("<2I", c["WAT"]); d["wat"] = (q(np.frombuffer(c["WAT"], "<u2", nv * 2, 8).reshape(-1, 2)), np.frombuffer(c["WAT"], "<f4", nv, 8 + nv * 4), np.frombuffer(c["WAT"], "<u4", nt * 3, 8 + nv * 8).reshape(-1, 3))
    d["mrk"] = q(np.frombuffer(c["MRK"], "<u2", offset=4).reshape(-1, 8))
    for k in ("BLD", "LIN", "PRP"): d[k.lower()] = json.loads(c[k])
    return d


CC = {0: (120, 140, 80), 1: (110, 150, 75), 2: (190, 175, 110), 3: (60, 90, 50), 4: (150, 150, 148), 5: (175, 168, 158), 6: (150, 140, 125), 7: (215, 200, 160), 8: (130, 105, 80), 9: (105, 125, 90), 10: (140, 160, 90), 11: (60, 90, 110), 12: (95, 120, 65), 13: (165, 155, 135), 14: (90, 150, 80),
      **{32 + i: c for i, c in enumerate([(205, 185, 115), (190, 180, 100), (130, 155, 80), (150, 120, 90), (200, 195, 90), (170, 165, 95), (120, 150, 85), (185, 165, 110)])}}
SC = {0: (62, 62, 66), 1: (88, 88, 92), 2: (110, 95, 100), 3: (170, 168, 165), 4: (165, 150, 125), 5: (185, 175, 165), 6: (105, 98, 92), 7: (150, 150, 155), 8: (160, 150, 145)}
RC = {"tile_red": (165, 75, 50), "tile_black": (60, 60, 65), "eternit": (125, 125, 125), "felt": (90, 90, 95), "thatch": (140, 115, 75), "glass": (180, 210, 220), "concrete": (160, 160, 160)}


def render(cx, cy, size, out, px=1600):
    s = px / size; ex, ny = cx - size / 2, cy + size / 2; im = Image.new("RGB", (px, px), (255, 0, 255)); d = ImageDraw.Draw(im)
    T = [((tx, ty), read(WORLD / "tiles" / f"{tx}_{ty}.dkt")) for tx in range(int(ex // TILE), int((ex + size) // TILE) + 1) for ty in range(int((ny - size) // TILE), int(ny // TILE) + 1) if (WORLD / "tiles" / f"{tx}_{ty}.dkt").exists()]
    lut = np.full((64, 3), 255, np.uint8)
    for k, v in CC.items(): lut[k] = v
    for (tx, ty), t in T:
        gy, gx = np.gradient(t["hgt"], 2.0); sh = np.clip(1 + (gx - gy) * 1.6, .45, 1.5); rgb = np.clip(lut[t["cls"] & 63] * sh[..., None], 0, 255).astype(np.uint8)[::-1]
        w = int(round(TILE * s)) + 1; im.paste(Image.fromarray(rgb).resize((w, w), 0), (int(round((tx * TILE - ex) * s)), int(round((ny - (ty + 1) * TILE) * s))))
    for (tx, ty), t in T:
        P = lambda v: [((x + tx * TILE - ex) * s, (ny - y - ty * TILE) * s) for x, y, *_ in v]
        if t["wat"]: [d.polygon(P(t["wat"][0][k]), fill=(70, 115, 140)) for k in t["wat"][2]]
        for L, v, tr, e in t["srf"]: [d.polygon(P(v[k]), fill=SC[L]) for k in tr]
        for m in t["mrk"]: d.polygon(P(m.reshape(4, 2)), fill=(245, 245, 245))
        for l in t["lin"]: d.line(P(l["p"]), fill={"hedge": (35, 85, 35), "bridge": (230, 160, 60), "railbridge": (230, 160, 60), "rail": (30, 30, 30)}.get(l["k"], (120, 90, 60)), width=max(1, int((l.get("w") or (.8 if l["k"] == "hedge" else .3)) * s)))
        for b in t["bld"]:
            d.polygon(P(b["ring"]), fill=RC.get(b["rmat"], (200, 60, 200)), outline=(30, 30, 30))
            for q in b.get("inset") or []: d.polygon(P(q[0]), fill=(115, 105, 100))
            if b.get("tower"): x, y, h, a, _ = b["tower"]; c, q = np.cos(a) * h, np.sin(a) * h; d.polygon(P([(x - c + q, y - q - c), (x + c + q, y + q - c), (x + c - q, y + q + c), (x - c - q, y - q + c)]), fill=(210, 110, 60), outline=(0, 0, 0))
            for r in b["rects"] or []: c, q = np.cos(r[4]), np.sin(r[4]); d.line(P([(r[0] - c * r[2], r[1] - q * r[2]), (r[0] + c * r[2], r[1] + q * r[2])]), fill=(235, 200, 180), width=max(1, int(.3 * s)))
        for p in t["prp"]:
            (x, y), = P([(p["x"], p["y"])]); r = max(1, (3.2 * p["s"] if p["k"] == "tree" else .5) * s); d.ellipse((x - r, y - r, x + r, y + r), outline=(25, 95, 30) if p["k"] == "tree" else (250, 220, 40), width=max(1, int(s * .4)))
    im.save(out); print("wrote", out, im.size)


def check_one(name):
    f = WORLD / "tiles" / f"{name}.dkt"; d = read(f); bad = []; h = d["hgt"]
    if h.shape != (251, 251) or not np.isfinite(h).all(): bad.append("height")
    for L, v, t, e in d["srf"]:
        if len(t) and t.max() >= len(v): bad.append(f"index L{L}")
        if (v < -.02).any() or (v > TILE + .02).any(): bad.append(f"outside L{L}")
        a = v[t]; cr = (a[:, 1, 0] - a[:, 0, 0]) * (a[:, 2, 1] - a[:, 0, 1]) - (a[:, 1, 1] - a[:, 0, 1]) * (a[:, 2, 0] - a[:, 0, 0])
        if (cr < -.02).any(): bad.append(f"winding L{L}")
    road = [(.5 * abs((v[t][:, 1, 0] - v[t][:, 0, 0]) * (v[t][:, 2, 1] - v[t][:, 0, 1]) - (v[t][:, 1, 1] - v[t][:, 0, 1]) * (v[t][:, 2, 0] - v[t][:, 0, 0]))).sum() for L, v, t, e in d["srf"] if L == 0]
    for b in d["bld"]:
        if not (1.5 <= b["eave"] <= 80): bad.append(f"eave {b['id']}={b['eave']}")
    seam = 0.
    x, y = map(int, name.split("_"))
    for dx, dy in ((1, 0), (0, 1)):
        g = WORLD / "tiles" / f"{x+dx}_{y+dy}.dkt"
        if g.exists(): o = read(g)["hgt"]; seam = max(seam, float(abs((h[:, -1] - o[:, 0]) if dx else (h[-1] - o[0])).max()))
    if seam > .011: bad.append(f"seam {seam:.3f}")
    return name, bad, sum(road), len(d["bld"]), seam


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--center"); ap.add_argument("--size", type=float, default=500); ap.add_argument("--out"); ap.add_argument("--check", action="store_true"); a = ap.parse_args()
    if a.center: render(*map(float, a.center.split(",")), a.size, a.out)
    if a.check:
        names = list(json.loads((WORLD / "manifest.json").read_text("utf-8"))["tiles"])
        with ProcessPoolExecutor(5) as ex: res = list(ex.map(check_one, names, chunksize=8))
        bad = [r for r in res if r[1]]; print(f"{len(res)} tiles, {len(bad)} with problems, max seam {max(r[4] for r in res):.4f} m, carriageway {sum(r[2] for r in res)/1e6:.3f} km2, {sum(r[3] for r in res)} buildings"); print(Counter(x.split("=")[0].split()[0] for r in bad for x in r[1])); [print(r[0], r[1][:4]) for r in bad[:12]]
