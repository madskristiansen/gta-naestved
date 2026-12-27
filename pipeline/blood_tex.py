"""Eight blood splats as alpha pictures (own work): python blood_tex.py <out dir>"""
import sys, os, numpy as np
from PIL import Image
from scipy import ndimage as ndi
o = sys.argv[1]; os.makedirs(o, exist_ok=True); n = 512; Y, X = np.mgrid[0:n, 0:n] / n * 2 - 1
for k in range(8):
    r = np.random.default_rng(k + 5); f = np.zeros((n, n)); long = k >= 5   # 5..7 are drawn out along x
    def drop(x, y, s, a=1., t=0.): u, v = (X - x) * np.cos(t) + (Y - y) * np.sin(t), -(X - x) * np.sin(t) + (Y - y) * np.cos(t); np.maximum(f, 1.25 - np.hypot(u / a, v) / s, out=f)
    for i in range(16): t = r.random() * 6.28; d = r.random() ** .7 * .24; drop(-.35 * long + d * np.cos(t) * (2 if long else 1), d * np.sin(t), .07 + .13 * r.random(), 1.5 if long else 1)
    for i in range(26):
        t = r.normal(0, .28) if long else r.random() * 6.28; d = .3 + .62 * r.random(); s = .05 * (1 - d) + .008 + .012 * r.random(); x0 = -.35 if long else 0; drop(x0 + d * np.cos(t) * (1.35 if long else 1), d * np.sin(t), s, 1.4 + 2.2 * r.random(), t)
        if r.random() < .5:
            for q in np.linspace(.15, d, 14): drop(x0 + q * np.cos(t) * (1.35 if long else 1), q * np.sin(t), .012 + .02 * (1 - q), 1.6, t)
    for i in range(70): t = r.normal(0, .5) if long else r.random() * 6.28; d = .3 + .68 * r.random(); drop((-.35 if long else 0) + d * np.cos(t) * (1.3 if long else 1), d * np.sin(t), .004 + .012 * r.random() ** 3)
    w = ndi.gaussian_filter(r.random((n, n)), 9); w = (w - w.min()) / np.ptp(w); a = np.clip((ndi.gaussian_filter(f, 1.2) - .25 + (w - .5) * .12) * 6, 0, 1) * np.clip((1 - np.maximum(abs(X), abs(Y))) * 14, 0, 1); d = .55 + .45 * w; Image.fromarray(np.dstack([(a * 255), (d * 255), a * 0]).astype(np.uint8)).save(f"{o}/blood{k}.png")
