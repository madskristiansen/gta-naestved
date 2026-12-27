"""Dresses the Rocketbox child (Female_Child_01, MIT licence) as the player's daughter: brown hair, grey top with a turquoise tie, black sleeves and leggings. python girl_make.py <girl/01> <people/p90>"""
import sys, os, shutil, numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
s, o = sys.argv[1:3]; os.makedirs(o, exist_ok=True); n = 2048; ld = lambda f: np.asarray(Image.open(f"{s}/{f}").convert("RGB")).astype(float) / 255
Y, X = np.mgrid[0:n, 0:n] / n; TEAL = np.array([.10, .62, .60]); lum = lambda a: a @ [.3, .59, .11]
FAIR = np.array([.775, .580, .465])   # wanted skin tone, sRGB: that of the player (p02)
def fair(a, where):
    """Evener skin: the broad tone is moved towards FAIR, the fine detail (lips, brows, creases) stays."""
    r, g, bl = a[..., 0], a[..., 1], a[..., 2]; m = where & (r > g) & (g > bl * .98) & (lum(a) > .26) & (r - bl > .08) & (r - bl < .55); q = ndi.gaussian_filter(m.astype(float), 24); low = np.stack([ndi.gaussian_filter(np.where(m, a[..., i], 0), 24) for i in range(3)], -1) / np.maximum(1e-3, q)[..., None]
    return a + (np.clip(a * (FAIR / np.maximum(.05, low)) ** 1.0, 0, 1) - a) * np.clip(ndi.gaussian_filter(ndi.binary_closing(m, iterations=6).astype(float), 12), 0, 1)[..., None]
hands = (Y < .275) & ((X < .19) | (X > .81)); BODY = fair(ld("body_color.tga"), hands); b = BODY.copy(); L = lum(b)
def flat(m, base): q = np.where(m, L, 0); k = ndi.gaussian_filter(q, 40) / np.maximum(1e-3, ndi.gaussian_filter(m.astype(float), 40)); return np.clip(L / np.maximum(.05, k), .55, 1.35)[..., None] * np.array(base)
def put(m, c): b[m] = c[m]
shirt = (X > .33) & (X < .667) & (Y > .02) & (Y < .87); purple = shirt & (b[..., 1] < .35 * np.maximum(b[..., 0], .15)); top = flat(shirt, [.70, .72, .74]); put(shirt, top)
hole = (np.hypot((X - .5) / .037, (Y - .413) / .03) < 1); b[hole] = [.35, .36, .38]
side = np.abs(X - .5); put(shirt & (((Y > .725) & (Y < .75)) | ((Y > .055) & (Y < .078))), flat(shirt, TEAL))
sl = (Y > .27) & (Y < .515) & ((X < .333) | (X > .667)); e = np.minimum(X, 1 - X); put(sl, flat(sl, [.035, .036, .042])); put(sl & (e > .285), flat(sl, [.70, .72, .74])); put(sl & (((e > .268) & (e < .287)) | ((e > .035) & (e < .05)) | ((e > .068) & (e < .073))), flat(sl, TEAL))
leg = (Y > .535) & ((X < .333) | (X > .667)); put(leg, flat(leg, [.036, .037, .043])); put(leg & (Y > .93) & (Y < .95), flat(leg, TEAL))
shoe = (Y < .285) & (((X > .11) & (X < .335)) | ((X > .665) & (X < .89))) & ~((b[..., 0] - b[..., 2] > .12) & (L > .4)); w = shoe & (L > .55); put(shoe, np.clip(L, .1, 1)[..., None] * np.array([.10, .10, .115])); put(w, L[..., None] * TEAL * 1.1)
im = Image.fromarray((np.clip(b, 0, 1) * 255).astype(np.uint8)); d = ImageDraw.Draw(im); T = tuple(int(v * 255) for v in TEAL); D = tuple(int(v * 190) for v in TEAL); c = n / 2
d.polygon([(c - 78, 880), (c - 118, 925), (c - 16, 1010), (c, 960)], fill=(205, 210, 214)); d.polygon([(c + 78, 880), (c + 118, 925), (c + 16, 1010), (c, 960)], fill=(205, 210, 214))
d.polygon([(c - 17, 950), (c + 17, 950), (c + 38, 1300), (c, 1350), (c - 38, 1300)], fill=T); d.line([(c - 17, 950), (c - 38, 1300), (c, 1350), (c + 38, 1300), (c + 17, 950)], fill=D, width=4); d.polygon([(c - 24, 935), (c + 24, 935), (c + 17, 985), (c - 17, 985)], fill=D)
im.save(o + "/body2_C.png")
# everyday clothes: lilac fleece with a rose zip and chest pocket, black leggings, green shoes
b = BODY.copy(); L = lum(b); rn = np.random.default_rng(4); cur = lambda k: (lambda a: (a - a.min()) / np.ptp(a))(ndi.gaussian_filter(rn.random((n, n)), k)); fl = np.clip(.80 + .55 * (cur(3.2) - .5) * 1.6 + .3 * (cur(7) - .5), .62, 1.1)[..., None]; LILAC = np.array([.80, .74, .87]); ROSE = np.array([.60, .36, .42]); CREAM = np.array([.80, .75, .68])
put(shirt, (flat(shirt, LILAC) * fl * 1.25)); b[hole] = CREAM * .7; put(sl, flat(sl, LILAC) * fl * 1.25); put(sl & (e < .035), flat(sl, ROSE)); ring_ = shirt & (np.hypot((X - .5) / .058, (Y - .418) / .052) < 1) & ~hole; put(ring_, flat(shirt, ROSE)); put(leg, flat(leg, [.028, .027, .030])); GREEN = np.array([.36, .44, .27]); put(shoe, np.clip(L * .6 + .45, 0, 1.1)[..., None] * GREEN); put(w, L[..., None] * CREAM)
im2 = Image.fromarray((np.clip(b, 0, 1) * 255).astype(np.uint8)); d = ImageDraw.Draw(im2); R_ = tuple(int(v * 255) for v in ROSE); K_ = tuple(int(v * 175) for v in ROSE); d.rectangle([c - 17, 930, c + 17, 1530], fill=R_); d.rectangle([c - 5, 930, c + 5, 1530], fill=(205, 205, 190)); d.rectangle([c - 7, 950, c + 7, 985], fill=(40, 36, 40))
for sx in (1,): d.rounded_rectangle([c + 62 * sx, 1075, c + 178 * sx, 1235], 8, fill=R_, outline=K_, width=5); d.line([(c + 88, 1085), (c + 88, 1225)], fill=K_, width=7)
im2.save(o + "/body_C.png")
h = ld("head_color.tga"); L = lum(h); r, g, bl = h[..., 0], h[..., 1], h[..., 2]; mx, mn = h.max(-1), h.min(-1); hue = np.where(mx == r, (g - bl) / np.maximum(.02, mx - mn) * 60, 90); m = np.clip((hue - 25) / 8, 0, 1) * ((Y < .47) | ((X > .55) & (Y > .62))); face = np.hypot((X - .5) / .145, (Y - .36) / .125) < 1; m[face] = 0
back = ((X < .20) | (X > .80)) & (Y < .40) & (L > .02); m[back & (hue > 14)] = 1; from scipy.sparse import coo_matrix; from scipy.sparse.csgraph import connected_components
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); from fbx_read import read, kid
def cut():
    """Texture area of the model's single ponytail, found as separate pieces of the unwrapped head that lie behind the skull."""
    O = next(q for q in read(s + "/person.fbx") if q[0] == "Objects"); q = max((n_ for n_ in O[2] if n_[0] == "Geometry" and kid(n_, "LayerElementMaterial")), key=lambda a: len(kid(a, "Vertices")[1][0])); V = kid(q, "Vertices")[1][0].reshape(-1, 3); I = kid(q, "PolygonVertexIndex")[1][0]; J = np.where(I < 0, ~I, I); pid = np.zeros(len(I), int); pid[1:] = np.cumsum(I < 0)[:-1]
    mt = kid(kid(q, "LayerElementMaterial"), "Materials")[1][0][pid]; U = kid(q, "LayerElementUV"); uv = kid(U, "UV")[1][0].reshape(-1, 2)[kid(U, "UVIndex")[1][0]]; h_ = mt == 1; k = np.unique(uv.round(4), axis=0, return_inverse=True)[1].ravel(); sm = (pid[1:] == pid[:-1]) & h_[1:]; _, c = connected_components(coo_matrix((np.ones(sm.sum()), (k[1:][sm], k[:-1][sm])), (k.max() + 1,) * 2), directed=False); im = Image.new("L", (n, n)); dr = ImageDraw.Draw(im); z = 0
    for w in np.unique(c[k[h_]]):
        a = h_ & (c[k] == w); P = V[J[a]]
        if P[:, 1].min() > 11 and uv[a][:, 0].min() > .5:
            z += 1
            for f in np.unique(pid[a]): dr.polygon([(u * n, (1 - v_) * n) for u, v_ in uv[pid == f]], fill=255, outline=255)
    print("ponytail pieces", z); return ndi.binary_dilation(np.asarray(im) > 0, iterations=3)
tail = cut(); m = ndi.gaussian_filter(m, 5)[..., None]; k = np.clip(L / .52, .12, 1.6)[..., None] ** 1.15; br = k * np.array([.30, .175, .10]); brow = Image.new("L", (n, n)); ImageDraw.Draw(brow).polygon([(u * n, v * n) for u, v in ((.325, .31), (.352, .25), (.385, .205), (.44, .175), (.49, .160), (.54, .170), (.60, .195), (.645, .235), (.675, .31))], fill=255); skin = ((np.asarray(brow) > 0) | (Y > .40) | (Y > .30) & (np.abs(X - .5) < .30)) & (m[..., 0] < .3) & ~ndi.binary_dilation(tail, iterations=12) & ~((Y > .655) & (X < .135)) & ~(np.hypot((X - .2625) / .085, (Y - .93) / .10) < 1); h = fair(h, skin) * (1 - m) + br * m
Image.fromarray(np.dstack([np.clip(h, 0, 1) * 255, np.where(tail, 0, 255)]).astype(np.uint8), "RGBA").save(o + "/head_C.png")
for k in ("body", "head"): Image.open(f"{s}/{k}_normal.tga").convert("RGB").save(f"{o}/{k}_N.png")
shutil.copy(s + "/person.fbx", o + "/person.fbx"); a = Image.new("RGB", (1600, 800)); a.paste(im2.resize((800, 800))); a.paste(Image.open(o + "/head_C.png").convert("RGB").resize((800, 800)), (800, 0)); a.save(o + "/../../girl/look.png")
