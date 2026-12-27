"""Dresses the Rocketbox child (Female_Child_01, MIT licence) as the player's daughter: brown hair, grey top with a turquoise tie, black sleeves and leggings. python girl_make.py <girl/01> <people/p90>"""
import sys, os, shutil, numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
s, o = sys.argv[1:3]; os.makedirs(o, exist_ok=True); n = 2048; ld = lambda f: np.asarray(Image.open(f"{s}/{f}").convert("RGB")).astype(float) / 255
Y, X = np.mgrid[0:n, 0:n] / n; TEAL = np.array([.10, .62, .60]); lum = lambda a: a @ [.3, .59, .11]
b = ld("body_color.tga"); L = lum(b)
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
im.save(o + "/body_C.png")
h = ld("head_color.tga"); L = lum(h); r, g, bl = h[..., 0], h[..., 1], h[..., 2]; mx, mn = h.max(-1), h.min(-1); hue = np.where(mx == r, (g - bl) / np.maximum(.02, mx - mn) * 60, 90); m = np.clip((hue - 25) / 8, 0, 1) * ((Y < .47) | ((X > .55) & (Y > .62))); face = np.hypot((X - .5) / .145, (Y - .36) / .125) < 1; m[face] = 0
back = ((X < .20) | (X > .80)) & (Y < .40) & (L > .02); m[back & (hue > 14)] = 1; tail = (X > .56) & (Y > .63) & ~((bl > g * .92)); m[tail] = 1; m = ndi.gaussian_filter(m, 5)[..., None]; k = np.clip(L / .52, .12, 1.6)[..., None] ** 1.15; br = k * np.array([.30, .175, .10]); h = h * (1 - m) + br * m
Image.fromarray((np.clip(h, 0, 1) * 255).astype(np.uint8)).save(o + "/head_C.png")
for k in ("body", "head"): Image.open(f"{s}/{k}_normal.tga").convert("RGB").save(f"{o}/{k}_N.png")
shutil.copy(s + "/person.fbx", o + "/person.fbx"); a = Image.new("RGB", (1600, 800)); a.paste(im.resize((800, 800))); a.paste(Image.open(o + "/head_C.png").resize((800, 800)), (800, 0)); a.save(o + "/../../girl/look.png")
