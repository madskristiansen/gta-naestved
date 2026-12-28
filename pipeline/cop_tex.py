"""Uniforms for the police on foot: light blue shirt, dark trousers and a dark vest with POLITI, painted on two of the Rocketbox figures' clothes.
Run: .venv/Scripts/python.exe cop_tex.py -> assets_src/police/T_Cop*.png"""
import os
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); O = os.path.join(R, "assets_src", "police"); K = 4   # pixels per unit of a 512 picture
def load(w): return Image.open(os.path.join(R, "assets_src/rb/people", w, "body_C.png")).convert("RGB")
def dye(a, box, to, gain=1.):
    """Another colour, the same folds."""
    x0, y0, x1, y1 = [v * K for v in box]; s = a[y0:y1, x0:x1]; l = s.mean(2, keepdims=True); a[y0:y1, x0:x1] = np.clip(np.array(to) * (1 + (l / max(l.mean(), 1) - 1) * gain), 0, 255)
def vest(im, x0, x1, back, front):
    """back and front: (hem, shoulder) in the picture; the back lies with its hem up."""
    g = np.asarray(im.convert("L").filter(ImageFilter.GaussianBlur(3))).astype(float); v = Image.new("RGBA", im.size, (0, 0, 0, 0)); d = ImageDraw.Draw(v); NAVY = (24, 28, 38, 255); SILVER = (205, 210, 212, 255); c = (x0 + x1) / 2 * K
    F = ImageFont.truetype("bahnschrift.ttf", 21 * K)
    for (hem, sh), up in ((back, False), (front, True)):
        lo, hi = sorted((hem, sh)); d.rectangle([x0 * K, lo * K, x1 * K, hi * K], fill=NAVY); s = 1 if up else -1   # s: which way is down
        for t in (62, 88): q = sorted(((sh + s * t) * K, (sh + s * (t + 7)) * K)); d.rectangle([x0 * K, q[0], x1 * K, q[1]], fill=SILVER)
        p = Image.new("RGBA", (120 * K, 30 * K), (0, 0, 0, 0)); ImageDraw.Draw(p).text((60 * K, 15 * K), "POLITI", font=F, fill=SILVER, anchor="mm", stroke_width=3, stroke_fill=SILVER); p = p if up else p.rotate(180); v.alpha_composite(p, (int(c - 60 * K), int((sh + s * 42) * K - 15 * K)))
    a = np.asarray(v).astype(float); m = a[..., 3:] / 255; lo = g[..., None] / max(g[(front[1] + 40) * K:(front[0]) * K, x0 * K:x1 * K].mean(), 1); b = np.asarray(im).astype(float); return Image.fromarray(np.clip(b * (1 - m) + a[..., :3] * np.clip(lo, .55, 1.3) * m, 0, 255).astype("uint8"))
im = load("p08"); vest(im, 170, 342, (34, 214), (420, 262)).save(O + "/T_Cop0.png")
im = load("p14"); a = np.asarray(im).astype(float).copy(); b = a.copy()
for x in ((0, 0, 154, 224), (356, 0, 512, 224)): dye(a, x, (33, 36, 48))
for x in ((154, 76, 356, 460), (0, 224, 148, 433), (366, 224, 512, 433)): dye(a, x, (138, 166, 200), .9)
sh = np.zeros(a.shape[:2], bool); sh[330 * K:, 120 * K:220 * K] = sh[330 * K:, 340 * K:408 * K] = True; brown = (b[..., 0] > b[..., 2] * 1.25) & sh; a[brown] = b[brown].mean(1, keepdims=True) * .45
vest(Image.fromarray(a.clip(0, 255).astype("uint8")), 160, 352, (100, 240), (425, 285)).save(O + "/T_Cop1.png")
