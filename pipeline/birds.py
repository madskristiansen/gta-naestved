"""Wild birds -> data/world/animals/birds.bin (own models, proportions judged by eye) and their calls -> data/world/animals/*.wav (made by arithmetic, not recordings).
Run: .venv/Scripts/python.exe birds.py [preview.png]. Axes: x forward, y left, z up, metres; origin in the middle of the body."""
import sys, wave
from animal_kit import *
def wing(nm, par, s, y0, y1, c0, c1, x0, x1, col, fing=0.):
    """a feathered plane from y0 to y1 with chord c0 to c1 and front edge x0 to x1, seen from both sides"""
    nu, nv = 13, 9; V, N, C, F = [], [], [], []
    for side in (1, -1):
        b = len(V)
        for i in range(nu):
            t = i / (nu - 1); y = y0 + (y1 - y0) * t; c = c0 + (c1 - c0) * t; c *= 1 - .10 * abs(np.sin(t * np.pi * (nu - 1) / 2)); r = np.sqrt(max(0, 1 - t ** 6)) if fing else 1; xf = x0 + (x1 - x0) * t
            for j in range(nv):
                q = j / (nv - 1); x = xf - c * r * q * (1 - fing * .35 * (i % 2)); z = .10 * c * np.sin(np.pi * min(1, q * 1.15) ** .7) * (1 - .6 * t) + side * .004 * (1 - q); V.append((x, s * y, z)); n = A((.25 * (q - .4), 0, side), float); N.append(n / np.linalg.norm(n)); C.append(col(t, q, side) * (1 - .10 * (j % 2) * (q > .4)))
        for i in range(nu - 1):
            for j in range(nv - 1): a = b + i * nv + j; f = [[a, a + 1, a + nv + 1], [a, a + nv + 1, a + nv]]; F += [g[::-1] for g in f] if (side > 0) == (s > 0) else f
    piv = (x0 - c0 * .3, s * y0, 0); return nm, par, piv, A(V) - A(piv), A(N), np.clip(A(C, float), 0, 255), A(F)
def bird(name, body, neck, head, bill, wings, col, legs, h, k, **kw):
    """neck: points and radii from the body up; head: (middle, radius, length); bill: (length, radius, drop, colour)"""
    P = [("body", -1, (0, 0, 0), body), ("neck", 0, neck[0][0], [(neck[i][0], neck[i + 1][0], neck[i][1], neck[i + 1][1]) for i in range(len(neck) - 1)], k * 1.8)]; hp, hr, hl = head; bl, br, dr, bc = bill
    tip = (hp[0] + hl + bl, 0, hp[2] - dr); root = (hp[0] + hl * .7, 0, hp[2] - hr * .15); P.append(("head", 1, neck[-1][0], [(hp, (hp[0] + hl * .55, 0, hp[2] - hr * .1), hr, hr * .82), (root, tip, br, br * .45, (1.35, .8))], k * .45))
    lx, ly, lz, lr, lc = legs; P.append(("legs", 0, (lx, 0, -lz * .35), sum([[((lx, s * ly, -lz * .3), (lx - .01, s * ly, -lz + lr), lr * 1.3, lr), *[((lx - .01, s * ly, -lz + lr), (lx + lr * 6 * np.cos(t), s * ly + lr * 6 * np.sin(t), -lz + lr * .6), lr, lr * .7) for t in (-.5, 0, .5)]] for s in (1, -1)], []), lr * .4))
    eye = (hp[0] + hl * .35, hr * .8, hp[2] + hr * .28)
    f = lambda p, n, nm: float(nm == "legs"); bx = hp[0] + hl * .55 + hr * .62; animal(name, P, paint(col[0], *col[1:], (lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - bx) * 400, 0, 1), bc), (f, lc), (near(eye, hr * .26), BLK)), h, k, kind="bird", **kw)
    O = SP[-1][1]; a, b, c0, c1, c2, sw, wc = wings; z = kw["shoulder"]
    for s, n in ((1, "l"), (-1, "r")):
        w = wing("w" + n, 0, s, kw["half"] * .75, a, c0, c1, z[0], z[0] + sw * .5, lambda t, q, u: A(wc(t * a / b, q, u), float)); i = len(O); O.append((w[0], 0, (w[2][0], w[2][1], z[1]), *w[3:]))
        w = wing("w" + n + "2", i, s, a, b, c1, c2, z[0] + sw * .5, z[0] - sw, lambda t, q, u: A(wc((a + (b - a) * t) / b, q, u), float), kw.get("fing", .4)); O.append((w[0], i, (w[2][0], w[2][1], z[1]), *w[3:]))
W = lambda *c: A(c, float); top = lambda a, b=.2: (lambda p, n, nm: (nm == "body") * np.clip((n[:, 2] - a) / b, 0, 1)); isb = lambda nm: nm == "body"
def tail(x, w): return lambda p, n, nm: (nm == "body") * np.clip((x - p[:, 0]) / w, 0, 1)
def swan(name, s, col, bc, bill=(236, 110, 30)):
    q = lambda *a: tuple(v * s for v in a); white = W(*col)
    bird(name, [(q(.20, 0, .0), q(-.16, 0, .02), .185 * s, .19 * s, (.95, .95)), (q(-.16, 0, .04), q(-.46, 0, .10), .17 * s, .045 * s), *[(q(.02, w * .11, .09), q(-.36, w * .07, .14), .10 * s, .05 * s, (.8, 1)) for w in (1, -1)]],
         [(q(.29, 0, .05), .085 * s), (q(.40, 0, .15), .058 * s), (q(.40, 0, .30), .043 * s), (q(.36, 0, .44), .037 * s), (q(.37, 0, .56), .034 * s), (q(.43, 0, .63), .034 * s)], (q(.44, 0, .635), .044 * s, .085 * s), (.095 * s, .021 * s, .055 * s, bill), (.52 * s, 1.12 * s, .33 * s, .28 * s, .12 * s, .10 * s, lambda t, q_, u: white),
         [col, (lambda p, n, nm: (nm == "head") * np.clip((.022 * s - np.linalg.norm(p - A(q(.525, 0, .650)), axis=1)) * 200, 0, 1), BLK)], (-.08 * s, .08 * s, .36 * s, .013 * s, (40, 38, 36)), .0105, .02 * s, shoulder=(.24 * s, .10 * s), half=.17 * s, stand=.36 * s, floats=.075 * s, wait=0, fing=.3)
swan("swan", 1., (238, 236, 228), None)
def duck(name, s, body, back, chest, hd, ring, bill, spec, legc=(222, 110, 30), curl=0, nk=1.):
    q = lambda *a: tuple(v * s for v in a); M = lambda p: np.clip(noise(p / s, 55) * .9 + .1, 0, 1)
    X = [(q(-.24, 0, .06), q(-.225, 0, .095), .011 * s, .006 * s)] if curl else []
    bird(name, [(q(.09, 0, 0), q(-.09, 0, .005), .086 * s, .088 * s, (.98, .92)), (q(-.09, 0, .015), q(-.27, 0, .05), .07 * s, .018 * s, (1.2, .8)), *[(q(.02, w * .055, .035), q(-.19, w * .025, .05), .045 * s, .02 * s) for w in (1, -1)]] + X,
         [(q(.13, 0, .035), .050 * s), (q(.165, 0, .08), .034 * s), (q(.17, 0, .08 + .055 * nk), .028 * s)], (q(.175, 0, .10 + .055 * nk), .034 * s, .055 * s), (.045 * s, .0135 * s, .016 * s, bill), (.20 * s, .44 * s, .125 * s, .115 * s, .045 * s, .045 * s, lambda t, q_, u: W(205, 200, 190) if u < 0 else W(*spec) if q_ > .62 and .12 < t < .42 else W(*back) * (.75 if t > .5 else 1)),
         [body, (lambda p, n, nm: isb(nm) * np.clip((n[:, 2] - .25) * 4, 0, 1), back), (lambda p, n, nm: isb(nm) * M(p) * .5, tuple(c * .55 for c in back)), (lambda p, n, nm: isb(nm) * np.clip((p[:, 0] - .085 * s) * 40, 0, 1) + (nm == "neck") * 1., chest), (tail(-.20 * s, .02 * s), (30, 28, 28) if curl else tuple(c * 1.15 for c in body)), (lambda p, n, nm: (nm == "head") + (nm == "neck") * np.clip((p[:, 2] - .088 * s) * 200, 0, 1), hd), (lambda p, n, nm: (nm == "neck") * np.clip((.005 * s - np.abs(p[:, 2] - .085 * s)) * 500, 0, 1) * ring, (236, 234, 228)), (lambda p, n, nm: isb(nm) * (np.abs(p[:, 0] + .10 * s) < .028 * s) * (np.abs(p[:, 2] - .035 * s) < .014 * s) * (np.abs(n[:, 1]) > .4), spec)],
         (-.02 * s, .04 * s, .15 * s, .006 * s, legc), .0055 * s ** 1.4, .010 * s, shoulder=(.10 * s, .05 * s), half=.08 * s, stand=.15 * s, floats=.035 * s, fing=.3)
duck("drake", 1., (178, 176, 170), (138, 128, 116), (92, 50, 32), (14, 74, 46), 1., (196, 176, 50), (40, 60, 150), curl=1)
duck("hen", .94, (150, 118, 80), (108, 82, 56), (138, 106, 72), (142, 112, 78), 0., (170, 104, 50), (44, 62, 146))
duck("goose", 1.45, (150, 140, 128), (112, 102, 92), (146, 134, 120), (132, 120, 106), 0., (226, 130, 70), (126, 118, 110), (214, 130, 118), nk=2.3)
def small(name, s, sh, col, bill, bl, wg, legc, lz, span, chord, nk=1., tl=1., fat=1., **kw):
    q = lambda *a: tuple(v * s for v in a)
    bird(name, [(q(.20, 0, .02), q(-.12, 0, 0), .15 * s * fat, .155 * s * fat, (.95, .95)), (q(-.12, 0, .01), q(-.34, 0, .01), .12 * s * fat, .06 * s, (1, .8)), (q(-.32, 0, .01), q(-.34 - .24 * tl, 0, -.01), .06 * s, .055 * s, (1.3, .32))],
         [(q(.24, 0, .06), .115 * s * fat), (q(.32, 0, .15 * nk + .02), .085 * s)], (q(.35, 0, .20 * nk + .02), .088 * s, .10 * s), (bl * s, .026 * s, .02 * s, bill), (span * .42, span, chord, chord * .95, chord * .45, span * .16, wg), col, (.0, .06 * s, lz * s, .013 * s, legc), .021 * s, .03 * s, shoulder=(.20 * s, .08 * s), half=.14 * s * fat, stand=lz * s, floats=.05 * s, **kw)
hood = lambda p, n, nm: float(nm in ("head", "neck"))
small("gull", .56, 0, [(240, 240, 238), (lambda p, n, nm: isb(nm) * np.clip((n[:, 2] - .15) * 4, 0, 1) * np.clip((p[:, 0] + .20) * 30, 0, 1) * np.clip((.13 - p[:, 0]) * 30, 0, 1), (150, 158, 168)), (lambda p, n, nm: isb(nm) * np.clip((-.17 - p[:, 0]) * 60, 0, 1) * np.clip((n[:, 2] + .2) * 4, 0, 1) * (p[:, 0] > -.25), (26, 26, 28))], (232, 190, 50), .11, lambda t, q, u: W(28, 28, 30) if t > .86 else W(236, 236, 234) if u < 0 or q > .86 else W(150, 158, 168), (226, 150, 140), .30, .70, .17, fat=.92, fing=.0)
small("crow", .48, 0, [(140, 136, 132), (hood, (18, 18, 22)), (lambda p, n, nm: isb(nm) * np.clip((-.02 - p[:, 0]) * 30, 0, 1) * np.clip((n[:, 2] + .15) * 4, 0, 1), (20, 20, 24)), (tail(-.15, .02), (18, 18, 22)), (lambda p, n, nm: isb(nm) * np.clip((p[:, 0] - .10) * 40, 0, 1) * np.clip(-n[:, 2] + .3, 0, 1), (30, 30, 34))], (22, 22, 24), .15, lambda t, q, u: W(22, 22, 27), (24, 24, 26), .33, .48, .17, fing=.9)
small("pigeon", .34, 0, [(120, 128, 142), (hood, (62, 78, 88)), (lambda p, n, nm: (nm == "neck") * 1., (70, 96, 92)), (lambda p, n, nm: isb(nm) * np.clip((n[:, 2] - .1) * 4, 0, 1), (156, 162, 172)), (lambda p, n, nm: isb(nm) * (np.abs(p[:, 0] + .055) < .008) * (np.abs(n[:, 1]) > .3), (36, 38, 44)), (tail(-.175, .01), (44, 46, 52))], (70, 66, 66), .07, lambda t, q, u: W(214, 216, 220) if u < 0 else W(40, 42, 50) if .68 < q < .78 or t > .85 else W(150, 156, 168), (196, 84, 74), .26, .33, .125, fat=1.08, nk=1.1, fing=.3)
small("sparrow", .15, 0, [(158, 146, 130), (lambda p, n, nm: isb(nm) * np.clip((n[:, 2] - .1) * 4, 0, 1), (120, 78, 46)), (lambda p, n, nm: isb(nm) * np.clip(np.sin(p[:, 1] * 420) * 2, 0, 1) * np.clip((n[:, 2] - .2) * 4, 0, 1), (46, 34, 26)), (lambda p, n, nm: (nm == "head") * np.clip((n[:, 2] + .1) * 4, 0, 1), (112, 100, 92)), (lambda p, n, nm: (nm in ("neck",)) * np.clip((-n[:, 2] + .1) * 4, 0, 1), (30, 26, 24))], (50, 44, 40), .07, lambda t, q, u: W(110, 80, 54), (150, 110, 90), .24, .115, .05, fat=1.15, fing=.3)
save("birds.bin", sys.argv[1] if len(sys.argv) > 1 else None)
# ------------------------------------------------------------------ calls
R = 32000; rng = np.random.default_rng(3)
def tone(f, a, form, rough=0., noise_=0., am=None):
    """a throat: harmonics of a gliding pitch f(t), shaped by resonances (Hz, width, strength)"""
    n = len(f); f = f * (1 + rough * np.convolve(rng.normal(size=n), np.ones(60) / 60 ** .5, "same") * .2); ph = 2 * np.pi * np.cumsum(f) / R; o = np.zeros(n)
    for h in range(1, 40):
        fh = f * h; g = sum(s * np.exp(-((fh - c) / w) ** 2) for c, w, s in form); g = np.where(fh < R * .45, g, 0); o += g * np.sin(ph * h + h)
    if noise_: w = rng.normal(size=n); S = np.fft.rfft(w); fr = np.fft.rfftfreq(n, 1 / R); w = np.fft.irfft(S * sum(s * np.exp(-((fr - c) / w_) ** 2) for c, w_, s in form), n); o = o / (np.abs(o).max() + 1e-9) + noise_ * w / (np.abs(w).max() + 1e-9)
    return o * a * (am if am is not None else 1)
def T(d): return np.linspace(0, 1, int(d * R))
def env(t, a=.08, r=.3): return np.minimum(1, t / a) * np.minimum(1, (1 - t) / r)
def gap(d): return np.zeros(int(d * R))
def quack(d, p, v): t = T(d); return tone(p * (1.12 - .30 * t), env(t, .06, .45) * v, [(1350, 420, 1.), (2500, 600, .7), (700, 300, .3)], .5, .15)
def out(name, x):
    d = int(.045 * R); y = x.copy()
    for k, g in ((1, .10), (3, .05)): y = np.concatenate([y, np.zeros(d * k)]); z = np.zeros_like(y); z[d * k:] = y[:-d * k] * g; y = y + z   # a little of the open air
    y = (y / np.abs(y).max() * 26000).astype("<i2"); f = wave.open(str(OUT / f"{name}.wav"), "wb"); f.setnchannels(1); f.setsampwidth(2); f.setframerate(R); f.writeframes(y.tobytes()); f.close()
out("hen_0", np.concatenate([x for i in range(6) for x in (quack(.24 - .02 * i, 265 - 9 * i, 1 - .12 * i), gap(.07))])); out("hen_1", np.concatenate([quack(.2, 240, 1), gap(.12), quack(.17, 232, .8)]))
out("drake_0", np.concatenate([x for i in range(2) for x in (tone(170 + 10 * T(.22), env(T(.22)), [(900, 300, 1.), (1900, 400, .5)], .9, .6), gap(.14))]))
def cry(d, a, b, c, v): t = T(d); return tone(np.interp(t, [0, .3, 1], [a, b, c]), env(t, .1, .35) * v, [(1500, 700, 1.), (3000, 900, .6), (900, 400, .4)], .12, .08)
out("gull_0", np.concatenate([cry(.55, 620, 980, 760, .9), gap(.1)] + [x for i in range(6) for x in (cry(.23, 760, 1010 - 15 * i, 800, 1 - .08 * i), gap(.05))])); out("gull_1", np.concatenate([cry(.42, 700, 900, 640, 1), gap(.22), cry(.5, 690, 930, 600, .8)])); out("gull_2", np.concatenate([x for i in range(3) for x in (cry(.12, 520, 560, 500, 1), gap(.08))]))
def caw(d, p, v): t = T(d); return tone(p * (1 + .12 * np.sin(np.pi * t)), env(t, .08, .3) * v, [(1250, 350, 1.), (1900, 450, .6)], 1.6, .55, .75 + .25 * np.sin(2 * np.pi * 85 * t * d))
out("crow_0", np.concatenate([x for _ in range(3) for x in (caw(.33, 300, 1), gap(.22))])); out("crow_1", np.concatenate([caw(.42, 285, 1), gap(.3), caw(.36, 280, .8)]))
def coo(d, a, b, v): t = T(d); return tone(np.interp(t, [0, .5, 1], [a, b, a]), env(t, .25, .4) * v, [(420, 130, 1.), (850, 200, .10)], .05, .03)
out("pigeon_0", np.concatenate([coo(.28, 380, 400, .6), gap(.05), coo(.55, 390, 450, 1), gap(.07), coo(.5, 390, 430, .9), gap(.1), coo(.2, 370, 385, .5), gap(.04), coo(.2, 370, 385, .4)]))
def chirp(d, a, b, c, v): t = T(d); return np.sin(2 * np.pi * np.cumsum(np.interp(t, [0, .4, 1], [a, b, c])) / R) * env(t, .15, .4) * v
for k in range(2): out(f"sparrow_{k}", np.concatenate([x for _ in range(5 + 3 * k) for x in (chirp(rng.uniform(.05, .10), rng.uniform(3300, 4200), rng.uniform(4600, 5600), rng.uniform(3000, 3900), rng.uniform(.6, 1)), gap(rng.uniform(.08, .28)))]))
def honk(d, p, v): t = T(d); return tone(np.interp(t, [0, .35, .5, 1], [p, p * 1.05, p * 1.42, p * 1.3]), env(t, .08, .3) * v, [(1100, 450, 1.), (2100, 600, .6)], .3, .12)
out("goose_0", np.concatenate([x for i in range(4) for x in (honk(.30, 400 + 40 * (i % 2), 1 - .3 * (i % 2)), gap(rng.uniform(.12, .5)))]))
t = T(.9); s = rng.normal(size=len(t)); S = np.fft.rfft(s); fr = np.fft.rfftfreq(len(t), 1 / R); out("swan_0", np.fft.irfft(S * np.exp(-((fr - 3600) / 1700) ** 2), len(t)) * env(t, .2, .5)); t = T(.35); out("swan_1", tone(230 + 40 * np.sin(np.pi * t), env(t), [(700, 250, 1.), (1300, 300, .4)], 1.2, .5))
t = T(.7); out("wings", np.convolve(rng.normal(size=len(t)), np.ones(9) / 9, "same") * (np.sin(2 * np.pi * 11 * t * .7) ** 2) ** 3 * env(t, .03, .7)); print("calls:", len(list(OUT.glob("*.wav"))))
