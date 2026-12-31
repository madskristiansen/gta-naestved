"""Which country a place is in, for the whole game: language of boards and people, rules of the road, borders.

    python -m dkgeo.lands <ne_10m_admin_0_countries_deu.geojson> <lands.gz> [--box W,S,E,N] [--exact osm_borders.json]

A net of 0.0025 degrees of latitude and longitude (280 m north to south, 160 m east to west in Denmark), so it does not care which zone the map is in and
can cover the whole earth. The sea belongs to the nearest country up to about 60 km out, 0 beyond. The borders are Natural Earth's as seen from
Germany, which are those most of the world recognises; they are up to 600 m off, so where dkgeo.borders
has made exact outlines those are used. File: gzip of "DKL1", rows, columns, west, south, step (doubles), number of countries, two
letters each from number 1, where each row's runs begin (uint32, rows + 1), then runs of (first column uint16, country uint8), rows from the south."""
import argparse, gzip, json, struct, time
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

STEP, BAND, EDGE, SEA = .0025, 500, 230, 60   # degrees; rows done at once, rows more on either side, km


def rings(g): return [r for p in ([g["coordinates"]] if g["type"] == "Polygon" else g["coordinates"]) for r in p[:1]], [r for p in ([g["coordinates"]] if g["type"] == "Polygon" else g["coordinates"]) for r in p[1:]]


def make(src, to, box, exact=None):
    t0 = time.time(); w, s, e, n = box; cols, rows = round((e - w) / STEP), round((n - s) / STEP); assert cols < 65536; L = {}; P = []
    for f in json.loads(Path(src).read_text("utf-8"))["features"]:
        p = f["properties"]; c = next((p[k] for k in ("ISO_A2", "ISO_A2_EH") if len(p.get(k) or "") == 2 and p[k] != "-9"), None)
        out, holes = rings(f["geometry"]); out = [np.array(r)[:, :2] for r in out]; holes = [np.array(r)[:, :2] for r in holes]
        out = [r for r in out if r[:, 0].max() > w - 1 and r[:, 0].min() < e + 1 and r[:, 1].max() > s - 1 and r[:, 1].min() < n + 1]
        if c and out: P.append((max(np.ptp(r[:, 0]) * np.ptp(r[:, 1]) for r in out), L.setdefault(c.lower(), len(L) + 1), out, holes))
    X = [(L[f["properties"]["ISO_A2"].lower()], *([np.array(r)[:, :2] for r in q] for q in rings(f["geometry"]))) for f in json.loads(Path(exact).read_text("utf-8"))["features"]] if exact else []
    P.sort(key=lambda q: -q[0]); assert len(L) < 256; start = [0]; run = []   # the small ones last, so San Marino is not under Italy
    for b in range(0, rows, BAND):
        lo, h = b - EDGE, BAND + 2 * EDGE; im = Image.new("L", (cols, h), 0); d = ImageDraw.Draw(im)
        def fill(d, k, out):   # pixel y is the row over the band's edge
            for r in out:
                y = (r[:, 1] - s) / STEP - lo
                if y.max() < 0 or y.min() > h: continue
                d.polygon(list(zip(((r[:, 0] - w) / STEP - .5).tolist(), (y - .5).tolist())), fill=k)
        for _, k, out, holes in P: fill(d, k, out)
        a = np.array(im)
        if X:   # what an exact country has beyond its outline goes to the nearest other
            jm = Image.new("L", (cols, h), 0); d = ImageDraw.Draw(jm)
            for k, out, _ in X: fill(d, k, out)
            q = np.array(jm); a[np.isin(a, [k for k, *_ in X])] = 0; a = np.where(q, q, a)
        lat = np.radians(s + (b + BAND / 2) * STEP); dist, (iy, ix) = ndimage.distance_transform_edt(a == 0, sampling=(111 * STEP, 111 * STEP * np.cos(lat)), return_indices=True); near = a[iy, ix]; near[dist > SEA] = 0
        for r in near[EDGE:EDGE + min(BAND, rows - b)]:
            i = np.flatnonzero(np.diff(r)) + 1; i = np.concatenate([[0], i]); run.append(np.rec.fromarrays([i.astype("<u2"), r[i]], dtype=[("x", "<u2"), ("k", "u1")]).tobytes()); start.append(start[-1] + len(i))
    raw = b"DKL1" + struct.pack("<iidddi", rows, cols, w, s, STEP, len(L)) + "".join(L).encode() + np.array(start, "<u4").tobytes() + b"".join(run); z = gzip.compress(raw, 9, mtime=0); Path(to).write_bytes(z)
    print(len(L), "countries,", start[-1], "runs,", len(z) // 1024, "KB,", f"{time.time() - t0:.0f} s"); return raw


def look(raw, lon, lat):
    rows, cols, w, s, st, n = struct.unpack_from("<iidddi", raw, 4); o = 4 + struct.calcsize("<iidddi"); names = raw[o:o + 2 * n].decode(); o += 2 * n; y, x = int((lat - s) / st), int((lon - w) / st)
    if not (0 <= y < rows and 0 <= x < cols): return ""
    a, b = struct.unpack_from("<II", raw, o + 4 * y); R = np.frombuffer(raw, np.dtype([("x", "<u2"), ("k", "u1")]), b - a, o + 4 * (rows + 1) + 3 * a); k = R["k"][np.searchsorted(R["x"], x, "right") - 1]; return names[2 * k - 2:2 * k] if k else ""


KNOWN = [("dk", 11.76, 55.23), ("dk", 11.349, 54.656), ("de", 11.229, 54.500), ("de", 9.433, 54.79), ("dk", 9.47, 55.04), ("se", 13.0, 55.6), ("de", 13.4, 52.5), ("pl", 14.65, 53.4), ("ua", 30.5, 50.45), ("ua", 34.1, 44.95), ("es", 2.17, 41.38), ("fr", 2.35, 48.85), ("li", 9.52, 47.14), ("sm", 12.45, 43.94), ("gb", -.1, 51.5), ("", -25, 50), ("dk", 14.9, 55.1), ("no", 5.3, 60.4), ("it", 9.2, 45.5)]
if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("src"); ap.add_argument("to"); ap.add_argument("--box", default="-32,27,70,72"); ap.add_argument("--exact"); a = ap.parse_args(); raw = make(a.src, a.to, tuple(map(float, a.box.split(","))), a.exact); bad = [(k, x, y, look(raw, x, y)) for k, x, y in KNOWN if look(raw, x, y) != k]; print("known places wrong:", bad)
