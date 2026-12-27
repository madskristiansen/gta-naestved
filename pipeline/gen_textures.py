"""Procedural textures the free libraries lack: Danish pavement slabs, eternit, cladding, wood panels, foliage clusters.
Also copies the downloaded CC0 textures to flat names and writes gen/meta.json with their mean linear colour."""
import json, shutil
from pathlib import Path
import numpy as np
from PIL import Image, ImageFilter
from scipy import ndimage as ndi
S = Path(__file__).resolve().parents[1] / "assets_src"; G = S / "gen"; N = 1024; rng = np.random.default_rng(7)

def noise(sc, seed=0):
    r = np.random.default_rng(seed).random((N, N)); a = ndi.gaussian_filter(r, sc, mode="wrap"); return (a - a.min()) / (a.max() - a.min())
def save(name, col, h, rough, depth):
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * depth; dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * depth; n = np.dstack([-dx, -dy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)  # DirectX: +Y down
    Image.fromarray((np.clip(col, 0, 1) * 255).astype(np.uint8)).save(G / f"{name}_C.png"); Image.fromarray(((n * .5 + .5) * 255).astype(np.uint8)).save(G / f"{name}_N.png"); Image.fromarray((np.clip(rough, 0, 1) * 255).astype(np.uint8)).save(G / f"{name}_R.png")
g3 = lambda a: np.repeat(a[..., None], 3, 2); y, x = np.mgrid[0:N, 0:N] / N

# pavement: 2.5 m = 4 x 0.625 m slabs, half bond
row = (y * 4).astype(int); u = (x * 4 + .5 * (row % 2)) % 1; v = (y * 4) % 1; e = np.minimum(np.minimum(u, 1 - u), np.minimum(v, 1 - v)); joint = np.clip(e / .012, 0, 1); ids = row * 7 + ((x * 4 + .5 * (row % 2)).astype(int) % 4); tone = np.random.default_rng(3).random(64)[ids % 64]
f = noise(1.2, 1); c = (.52 + .10 * tone + .10 * (f - .5) + .10 * (noise(40, 2) - .5)) * (.45 + .55 * joint); save("Slabs", g3(c), joint * .6 + f * .12, .82 - .05 * f, 6)
# corrugated eternit: 7 waves per 1.2 m, sheets
w = .5 + .5 * np.cos(x * 7 * 2 * np.pi); lap = np.clip((y * 1 % 1) / .02, 0, 1); d = noise(18, 4); lich = np.clip((noise(5, 5) - .56) * 5, 0, 1); c = g3((.50 + .14 * w - .12 * d) * (.7 + .3 * lap)); c = c * (1 - .35 * lich[..., None]) + np.array([.42, .44, .30]) * .35 * lich[..., None]; save("Eternit", c, w * 3 + lap * .5 + noise(1, 6) * .15, .86 + 0 * w, 9)
# trapezoid metal cladding: 6 ribs per 1.2 m
r = np.clip(np.abs(((x * 6) % 1) - .5) * 6 - .8, 0, 1); save("Cladding", g3(.60 + .05 * r + .05 * (noise(60, 7) - .5)), r * 3, .42 + .08 * noise(20, 8), 9)
# vertical timber boards: 8 per m
b = (x * 8).astype(int); t = np.random.default_rng(5).random(8)[b % 8]; q = (x * 8) % 1; j = np.clip(np.minimum(q, 1 - q) / .05, 0, 1); gr = ndi.gaussian_filter(np.random.default_rng(9).random((N, N)), (40, .9), mode="wrap"); gr = (gr - gr.min()) / (gr.max() - gr.min()); save("Boards", g3((.48 + .16 * t + .28 * (gr - .5)) * (.3 + .7 * j)), j + gr * .25, .78 + .1 * gr, 5)
# thatch / felt
gr = ndi.gaussian_filter(np.random.default_rng(11).random((N, N)), (14, .8), mode="wrap"); gr = (gr - gr.min()) / (gr.max() - gr.min()); save("Thatch", g3(.25 + .5 * gr), gr * 2, .95 + 0 * gr, 6)
z = noise(.7, 12); save("Felt", g3(.42 + .2 * z + .12 * (noise(50, 13) - .5)), z * .4, .9 + 0 * z, 4)
# foliage clusters from real leaf scans
def leaves(sets):
    out = []
    for s in sets:
        d = S / "tex" / "x" / s; p = next(d.glob("*_Color.png")); o = Image.open(next(d.glob("*_Opacity.png"))).convert("L").resize((N, N)); im = Image.open(p).convert("RGB").resize((N, N)); im.putalpha(o); lab, k = ndi.label(np.asarray(o) > 128)
        for sl in ndi.find_objects(lab):
            if (sl[0].stop - sl[0].start) > 60 and (sl[1].stop - sl[1].start) > 40: out.append(im.crop((sl[1].start, sl[0].start, sl[1].stop, sl[0].stop)))
    return out
def cluster(name, sets, count, size, fill):
    L = leaves(sets); PAD = 128; im = Image.new("RGBA", (N + 2 * PAD, N + 2 * PAD), (0, 0, 0, 0))
    for i in range(count):
        a = rng.random() * 6.283; rr = np.sqrt(rng.random()) * (.44 if not fill else .8) * N; px, py = (N / 2 + rr * np.cos(a), N / 2 + rr * np.sin(a)) if not fill else rng.random(2) * N
        l = L[rng.integers(len(L))]; k = size * rng.uniform(.7, 1.2) / max(l.size); q = l.resize((max(2, int(l.width * k)), max(2, int(l.height * k))), Image.LANCZOS).rotate(rng.random() * 360, expand=True); sh = .5 + .5 * i / count; A = np.asarray(q).astype(float); A[..., :3] *= sh; q = Image.fromarray(A.astype(np.uint8), "RGBA")
        for ox in ((0, N, -N) if fill else (0,)):
            for oy in ((0, N, -N) if fill else (0,)):
                a0, b0 = int(px - q.width / 2 + ox) + PAD, int(py - q.height / 2 + oy) + PAD
                if a0 >= 0 and b0 >= 0 and a0 + q.width <= im.width and b0 + q.height <= im.height: im.alpha_composite(q, (a0, b0))
    im = im.crop((PAD, PAD, PAD + N, PAD + N))
    A = np.asarray(im).astype(float); m = A[..., 3] > 100; avg = A[m][:, :3].mean(0); rgb = np.where(m[..., None], A[..., :3], avg)
    if not fill: Image.fromarray(np.dstack([rgb, np.where(m, 255, 0)]).astype(np.uint8), "RGBA").save(G / f"{name}_C.png")
    else: h = ndi.gaussian_filter(rgb.mean(2) / 255, 1.5, mode="wrap"); save(name, np.where(m[..., None], rgb, avg * .35) / 255, h, .75 + 0 * h, 14)
    print(name, "coverage", round(float(m.mean()), 2))
cluster("Leaves", ["LeafSet024", "LeafSet001"], 150, 150, False); cluster("Hedge", ["LeafSet024"], 1500, 62, True)
for n in ("Asphalt031", "Bark012", "Bricks105", "Concrete034", "Grass004", "Gravel043", "Ground103", "PavingStones070", "Plaster001", "RoofingTiles010"):
    for a, b in (("Color", "C"), ("NormalDX", "N"), ("Roughness", "R")): shutil.copy(next((S / "tex" / "x" / n).glob(f"*_{a}.jpg")), G / f"{n}_{b}.jpg")
M = {}
for f in sorted(G.glob("*_C.*")):
    im = np.asarray(Image.open(f)).astype(float) / 255; c = im[..., :3]; l = np.where(c <= .04045, c / 12.92, ((c + .055) / 1.055) ** 2.4); M[f.stem[:-2]] = [round(float(v), 4) for v in (l[im[..., 3] > .5] if im.shape[2] == 4 else l.reshape(-1, 3)).mean(0)]
(G / "meta.json").write_text(json.dumps(M)); print(M)
