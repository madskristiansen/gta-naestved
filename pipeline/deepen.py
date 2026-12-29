"""One-time change of finished tiles to the deeper water of dkgeo.raster.water (2.5 m -> up to 6 m), without building the region anew.
Run: .venv/Scripts/python.exe deepen.py; does nothing when it has been done (manifest: "deep")."""
import json, struct, zlib, sys, numpy as np
from pathlib import Path
from scipy import ndimage as ndi
W = Path(__file__).resolve().parent.parent / "data/world"; mf = W / "manifest.json"; m = json.loads(mf.read_text("utf-8")); BED = 11
if m.get("deep"): sys.exit("done already")
def chunks(raw):
    n, = struct.unpack_from("<I", raw, 4); o = 8; C = []
    for _ in range(n): t = raw[o:o + 4]; l, = struct.unpack_from("<I", raw, o + 4); C.append((t, raw[o + 8:o + 8 + l])); o += 8 + l
    assert o == len(raw); return C
F = {tuple(map(int, f.stem.split("_"))): f for f in (W / "tiles").glob("*.dkt")}; K = np.array(list(F)); lo = K.min(0); s = (K.max(0) - lo + 1) * 250 + 1; mask = np.zeros((s[1], s[0]), bool)
at = lambda k: (slice((k[1] - lo[1]) * 250, (k[1] - lo[1]) * 250 + 251), slice((k[0] - lo[0]) * 250, (k[0] - lo[0]) * 250 + 251)); known = np.zeros_like(mask); D = {}
for k, f in F.items():
    C = dict(chunks(zlib.decompress(f.read_bytes()[4:]))); n, = struct.unpack_from("<I", C[b"CLS "]); assert n == 251; mask[at(k)] |= (np.frombuffer(C[b"CLS "], np.uint8, n * n, 4).reshape(n, n) & 63) == BED; known[at(k)] = True
d = ndi.distance_transform_edt(mask | ~known) * 2; extra = np.where(mask, np.clip((d - 2.5 / .35) * .2, 0, 3.5), 0); t = 0
for k, f in F.items():
    x = extra[at(k)]
    if x.max() < .01: continue
    C = chunks(zlib.decompress(f.read_bytes()[4:])); out = []
    for tag, b in C:
        if tag == b"HGT ": n, base, q = struct.unpack_from("<Iff", b); h = np.frombuffer(b, "<u2", n * n, 12).reshape(n, n) * q + base - x; base = float(h.min()) - 1; b = struct.pack("<Iff", n, base, .01) + np.rint((h - base) * 100).astype("<u2").tobytes()
        out.append((tag, b))
    raw = b"DKT1" + struct.pack("<I", len(out)) + b"".join(a + struct.pack("<I", len(b)) + b for a, b in out); p = f.with_suffix(".part"); p.write_bytes(struct.pack("<I", len(raw)) + zlib.compress(raw, 6)); p.replace(f); t += 1
m["deep"] = 1; mf.write_text(json.dumps(m, indent=1), "utf-8"); print(len(F), "tiles,", t, "made deeper, most", round(float(extra.max()), 2), "m; water", round(mask.sum() * 4 / 1e6, 2), "km2")
