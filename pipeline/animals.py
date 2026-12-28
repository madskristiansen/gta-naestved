"""Animals for the zoo -> data/world/animals/animals.bin. Own models: every body part is a soft blend of tapered capsules, turned into a mesh with surface nets.
Parts hang together in joints and are moved by the game. Axes: x forward, y left, z up, metres. Proportions are judged by eye from general knowledge.
Run: .venv/Scripts/python.exe animals.py [preview.png]"""
import sys, json, numpy as np
from pathlib import Path
from scipy.ndimage import gaussian_filter
OUT = Path(__file__).resolve().parent.parent / "data/world/animals"; A = np.array
NG = gaussian_filter(np.random.default_rng(5).normal(size=(64, 64, 64)), 1.1, mode="wrap"); NG /= NG.std()
def noise(p, f):
    q = np.asarray(p) * f; i = np.floor(q).astype(int); t = q - i; t = t * t * (3 - 2 * t); r = 0
    for k in range(8): d = A([k & 1, k >> 1 & 1, k >> 2]); w = np.prod(np.where(d, t, 1 - t), -1); j = (i + d) % 64; r = r + w * NG[j[..., 0], j[..., 1], j[..., 2]]
    return r
def field(p, prims, k):
    """smooth union; a primitive is (a, b, ra, rb[, (sy, sz) squash across])"""
    D = []
    for q in prims:
        a, b, ra, rb = A(q[0], float), A(q[1], float), q[2], q[3]; s = A((1,) + tuple(q[4]) if len(q) > 4 else (1, 1, 1), float); ab = (b - a) / s; u = (p - a) / s; t = np.clip((u @ ab) / max(1e-9, ab @ ab), 0, 1); D.append((np.linalg.norm(u - t[..., None] * ab, axis=-1) - (ra + (rb - ra) * t)) * min(s))
    D = np.stack(D); m = D.min(0); return m - k * np.log(np.exp(-(D - m) / k).sum(0))
def surf(f, lo, hi, h):
    """surface nets"""
    n = np.ceil((hi - lo) / h).astype(int) + 1; ax = [lo[i] + h * np.arange(n[i]) for i in range(3)]; G = np.stack(np.meshgrid(*ax, indexing="ij"), -1); v = f(G); s = v < 0
    c = [(i, j, k) for i in (0, 1) for j in (0, 1) for k in (0, 1)]; S = lambda a, d: a[d[0]:n[0] - 1 + d[0], d[1]:n[1] - 1 + d[1], d[2]:n[2] - 1 + d[2]]; cnt = sum(S(s, d).astype(int) for d in c); act = (cnt > 0) & (cnt < 8); idx = -np.ones(act.shape, int); idx[act] = np.arange(act.sum()); P = np.zeros((act.sum(), 3)); W = np.zeros(act.sum())
    for a in range(8):
        for ax_ in range(3):
            d0 = list(c[a])
            if d0[ax_]: continue
            d1 = d0.copy(); d1[ax_] = 1; v0, v1 = S(v, d0)[act], S(v, d1)[act]; x = (v0 < 0) != (v1 < 0); t = np.where(x, v0 / np.where(x, v0 - v1, 1), 0); q = np.tile(A(d0, float), (len(t), 1)); q[:, ax_] = t; P[x] += q[x]; W[x] += 1
    base = np.argwhere(act); V = lo + (base + P / W[:, None]) * h; F = []
    for ax_ in range(3):
        e = [0, 0, 0]; e[ax_] = 1; b, c_ = (ax_ + 1) % 3, (ax_ + 2) % 3; I = np.argwhere(s != np.roll(s, -1, ax_)); I = I[(I[:, ax_] < n[ax_] - 1) & (I[:, b] > 0) & (I[:, c_] > 0) & (I[:, b] < n[b] - 1) & (I[:, c_] < n[c_] - 1)]
        def at(db, dc): J = I.copy(); J[:, b] -= db; J[:, c_] -= dc; return idx[J[:, 0], J[:, 1], J[:, 2]]
        q = np.stack([at(1, 1), at(0, 1), at(0, 0), at(1, 0)], 1); fl = s[I[:, 0], I[:, 1], I[:, 2]]; q[~fl] = q[~fl][:, ::-1]; F += [q[:, [0, 1, 2]], q[:, [0, 2, 3]]]
    return V, np.concatenate(F)
SP = []
def animal(name, parts, col, h, k, bump=(0, 1), **kw):
    """parts: name, parent, pivot, primitives, own blend"""
    O = []
    for nm, par, piv, pr, *kk in parts:
        kb = kk[0] if kk else k; f0 = lambda p: field(p, pr, kb); f = (lambda p: f0(p) + bump[0] * noise(p, bump[1])) if bump[0] and nm not in ("fl2", "fr2", "hl2", "hr2") else f0
        r = max(max(q[2], q[3]) * max(q[4] if len(q) > 4 else (1,)) for q in pr) + kb * 1.5 + h * 2; pt = A([q[i] for q in pr for i in (0, 1)], float); hh = h * (.75 if nm in ("head",) else 1) * 1.3; V, F = surf(f, pt.min(0) - r, pt.max(0) + r, hh); e = hh * .5; N = np.stack([f(V + d) - f(V - d) for d in np.eye(3) * e], 1); N /= np.linalg.norm(N, axis=1)[:, None] + 1e-9
        C = np.clip(np.asarray([col(V, N, nm)]).reshape(-1, 3) * (1 + .07 * noise(V, 90)[:, None] + .05 * noise(V, 25)[:, None]), 0, 255); fur = np.random.default_rng(1).normal(size=N.shape) * .10; N = N + fur; N /= np.linalg.norm(N, axis=1)[:, None]; O.append((nm, par, piv, V - A(piv), N, C, F))
    SP.append((name, O, kw)); print(f"{name:10} {sum(len(o[3]) for o in O):6} points {sum(len(o[6]) for o in O):6} triangles")
def mix(a, b, t): t = np.clip(t, 0, 1)[..., None]; return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t
def paint(base, *layers):
    def f(p, n, nm):
        c = np.tile(A(base, float), (len(p), 1))
        for w, col in layers: c = mix(c, col, w(p, n, nm))
        return c
    return f
def quad(L, H, W, chest, belly, rump, neck, head, legs, tail, ears=(), extra=(), hextra=(), toe=(.05, .03), hock=.42, stance=None, kn=.5, kb=None):
    """L: shoulder to hip, H: height of those joints, W: half the track; neck: (top x, top z, r base, r top); head: (nose x, nose z, r skull, r nose); legs: (r top, r knee, r foot)"""
    xs, xh = L / 2, -L / 2; z = H; B = [((xs, 0, z - .1 * chest), (xs - L * .22, 0, z - .12 * chest), chest, chest * .97, (.82, 1)), ((xs - L * .25, 0, z - .1 * belly), (xh + L * .25, 0, z - .06 * belly), belly, belly, (.86, 1)), ((xh + L * .2, 0, z), (xh - rump * .15, 0, z), rump, rump * .9, (.84, 1))] + list(extra)
    nb = (xs + chest * .35, 0, z + chest * .25); nt = (neck[0], 0, neck[1]); hp = nt; hn = (head[0], 0, head[1]); hm = tuple(A(hp) * .45 + A(hn) * .55)
    P = [("body", -1, (0, 0, z), B), ("neck", 0, nb, [((xs, 0, z), nb, neck[2] * 1.05, neck[2], (.85, 1)), (nb, nt, neck[2], neck[3], (.85, 1))]), ("head", 1, nt, [(hp, tuple(A(hp) * .7 + A(hn) * .3), head[2], head[2] * .95, (.92, 1)), (hm, hn, head[2] * .72, head[3], (.95, .9))] + list(ears) + list(hextra))]
    for i, (n, x, s) in enumerate((("fl", xs, 1), ("fr", xs, -1), ("hl", xh, 1), ("hr", xh, -1))):
        fr = i < 2; t = A((x, s * W, z)); kz = z * (kn if fr else hock); r0, r1, r2 = legs; f = A((x + (.0 if fr else -.02 * H), s * W, r2 * .9))
        if fr: k = A((x - .02 * H, s * W, kz)); U = [(t, tuple(k), r0 * .95, r1, (.8, 1))]
        else: st = A((x + .10 * H, s * W, z * .70)); k = A((x - .13 * H, s * W, kz)); U = [(t, tuple(st), r0 * 1.25, r0 * .85, (.7, 1)), (tuple(st), tuple(k), r0 * .8, r1 * .9)]
        P.append((n, 0, tuple(t), [tuple(U[0])] + U[1:], legs[0] * .25)); P.append((n + "2", len(P) - 1, tuple(k), [(tuple(k), tuple(f + A((0, 0, r2 * 1.2))), r1 * .95, r2 * .85), (tuple(f), tuple(f + A((toe[0], 0, 0))), r2, toe[1])], r2 * .3))
    tb = A((xh - rump * .75, 0, z + rump * .35)); T = [A(q) for q in tail[0]]; r = tail[1]; pts = [tb] + [tb + q for q in T]; m = max(1, len(T) // 2)
    P.append(("tail", 0, tuple(tb), [(tuple(pts[i]), tuple(pts[i + 1]), r[i], r[i + 1]) for i in range(m)], r[0] * .3)); 
    if len(T) > 1: P.append(("tail2", len(P) - 1, tuple(pts[m]), [(tuple(pts[i]), tuple(pts[i + 1]), r[i], r[i + 1]) for i in range(m, len(T))], r[-1] * .3))
    return P
def pair(f): return [f(1), f(-1)]
def eyes(x, y, z, r): return [((x, s * y, z), (x, s * y, z), r, r) for s in (1, -1)]
def near(q, r):
    """a round spot on the head, on both sides, moved to where the skin is"""
    q = A(q, float)
    def f(p, n, nm):
        if nm != "head": return np.zeros(len(p))
        w = 0
        for k in ((1, 1, 1), (1, -1, 1)): c = p[np.argmin(np.linalg.norm(p - q * k, axis=1))]; w = np.maximum(w, np.clip((r - np.linalg.norm(p - c, axis=1)) / (r * .25), 0, 1))
        return w
    return f
def only(*nms): return lambda p, n, nm: np.full(len(p), float(nm in nms))
BLK = (10, 9, 8)

# ---------------------------------------------------------------- cats
def cat(name, s, base, white, stripes, tail, cub=1., hs=1., **kw):
    q = lambda *a: tuple(v * s for v in a); hx, hz = .98 * s, .93 * s; hr = .135 * s * hs; nx = hx + .22 * s * hs ** .5; nz = hz - .055 * s * hs
    e = (hx + .125 * s * hs, .066 * s * hs, hz + .045 * s * hs)
    P = quad(.92 * s, .66 * s, .125 * s, .225 * s, .195 * s, .19 * s, (hx, hz, .16 * s, .125 * s), (nx, nz, hr, .058 * s * hs), q(.105, .066, .058), tail(s), ears=pair(lambda w: ((hx - .02 * s, w * .092 * s * hs, hz + .10 * s * hs), (hx - .03 * s, w * .115 * s * hs, hz + .165 * s * hs), .042 * s * hs, .026 * s * hs)) + kw.pop("ex", lambda *a: [])(hx, hz, s), hextra=pair(lambda w: ((nx - .03 * s, w * .032 * s * hs, nz - .012 * s), (nx - .01 * s, w * .03 * s * hs, nz - .015 * s), .042 * s * hs, .036 * s * hs)) + [((hx + .02 * s, 0, hz - .06 * s), (nx - .05 * s, 0, nz - .05 * s), .075 * s * hs, .035 * s * hs)], toe=q(.06, .05), hock=.36, kn=.46)
    under = lambda p, n, nm: np.where(nm in ("body", "neck"), np.clip((-n[:, 2] - .35) * 3, 0, 1), 0) + np.where(nm == "head", np.clip((hz - .055 * s - p[:, 2]) / (.03 * s), 0, 1) * np.clip((p[:, 0] - hx) / (.04 * s), 0, 1), 0) + (nm.endswith("2") and nm[0] in "fh") * .45
    brow = lambda p, n, nm: near((e[0] - .005 * s, e[1] * 1.05, e[2] + .035 * s * hs), .032 * s * hs)(p, n, nm)
    animal(name, P, paint(base, (under, white), (brow, white), (lambda p, n, nm: stripes(p, n, nm, s, hx, hz), BLK), (near((nx + .045 * s * hs, 0, nz + .022 * s * hs), .03 * s * hs), (150, 80, 70)), (near(e, .021 * s * hs), (196, 150, 40)), (near((e[0] + .012 * s, e[1], e[2]), .0125 * s * hs), BLK)), .0145 * s ** .7, .022 * s, bump=(.0022 * s, 40 / s), hip=.66 * s, **kw)
def tig(p, n, nm, s, hx, hz):
    x = p[:, 0] / s; z = p[:, 2] / s; w = noise(p / s, 5) * .35 + noise(p / s, 11) * .12
    if nm == "head": r = np.hypot(p[:, 1] / s * 1.3, (p[:, 2] - hz) / s + .02); g = np.clip((np.sin(r * 85 + w * 2) - .25) * 3, 0, 1) * np.clip((.13 - (p[:, 0] - hx) / s) * 12, 0, 1); return g * (np.abs(p[:, 1]) / s > .012)
    if nm.startswith("tail"): return np.clip((np.sin((p[:, 0] - p[:, 2]) / s * 42) - .05) * 3, 0, 1)
    if nm[0] in "fh" : return np.clip((np.sin(z * 48 + w * 3) - (.55 if nm[0] == "h" else .8)) * 4, 0, 1) * (z > .12)
    return np.clip((np.sin(x * 36 + w * 5.5 + np.abs(z - .7) * 4) - .35 + np.clip(.62 - z, 0, 1) * 2.2) * 3.5, 0, 1)
ctail = lambda s: ([(-.16 * s, 0, -.12 * s), (-.30 * s, 0, -.30 * s), (-.46 * s, 0, -.36 * s), (-.64 * s, 0, -.30 * s)], [.05 * s, .042 * s, .038 * s, .036 * s, .03 * s])
cat("tiger", 1.28, (196, 104, 34), (226, 216, 198), tig, ctail, speed=.9)
cat("cub", .52, (204, 122, 46), (230, 222, 206), tig, ctail, hs=1.42, speed=.6)
def spots(p, n, nm, s, hx, hz): return np.clip((noise(p / s, 15) - 1.0) * 3, 0, 1) * .75 * (p[:, 2] > .1) + (nm == "tail2") * 1. + (nm == "head") * np.clip((p[:, 2] - hz - .175 * s) / .02, 0, 1)
cat("lynx", .82, (158, 126, 92), (214, 202, 184), spots, lambda s: ([(-.07 * s, 0, -.03 * s), (-.15 * s, 0, -.07 * s)], [.05 * s, .05 * s, .045 * s]), hs=1.12, speed=.8, ex=lambda x, z, s: pair(lambda w: ((x - .03 * s, w * .125 * s, z + .19 * s), (x - .04 * s, w * .135 * s, z + .27 * s), .012 * s, .005 * s)) + pair(lambda w: ((x + .03 * s, w * .10 * s, z - .06 * s), (x + .0 * s, w * .125 * s, z - .15 * s), .055 * s, .02 * s)))
# ---------------------------------------------------------------- hoofed animals
def ear(x, z, y, dx, dy, dz, r): return pair(lambda w: ((x, w * y, z), (x + dx, w * (y + dy), z + dz), r, r * .45, ))
hoof = lambda c, h: (lambda p, n, nm: (nm.endswith("2") and nm[0] in "fh") * np.clip((h - p[:, 2]) / (h * .3), 0, 1))
def hoofed(name, P, base, belly, eye, er, hz, *lay, h=.02, k=.03, **kw): animal(name, P, paint(base, (lambda p, n, nm: (nm in ("body", "neck")) * np.clip((-n[:, 2] - .3) * 2, 0, 1), belly), *lay, (hoof(None, hz), (34, 28, 24)), (near(eye, er), BLK)), h, k, **kw)
hoofed("camel", quad(1.35, 1.32, .19, .40, .43, .33, (1.62, 1.98, .19, .115), (2.02, 1.93, .125, .072), (.13, .068, .075), ([(-.10, 0, -.22), (-.13, 0, -.50)], [.045, .03, .05]), ears=ear(1.58, 2.09, .09, -.04, .03, .08, .03), extra=[((.34, 0, 1.62), (.30, 0, 2.02), .22, .10, (.75, 1)), ((-.38, 0, 1.62), (-.40, 0, 1.98), .23, .10, (.75, 1)), ((.2, 0, 1.2), (-.2, 0, 1.18), .44, .42, (.86, 1))], hextra=[((1.92, 0, 1.87), (2.0, 0, 1.83), .06, .05), ((1.55, 0, 2.08), (1.62, 0, 2.12), .06, .05)], toe=(.08, .06)), (150, 108, 66), (120, 84, 50), (1.735, .098, 2.02), .028, .05, (lambda p, n, nm: (nm == "body") * np.clip((p[:, 2] - 1.78) * 5, 0, 1) + (nm == "neck") * np.clip((-n[:, 2] - .1) * 2, 0, 1) + (nm == "head") * np.clip((p[:, 2] - 2.11) * 20, 0, 1), (92, 60, 34)), h=.028, k=.05, bump=(.007, 11), speed=.9, hip=1.32)
def wool(name, col, s=1., **kw): hoofed(name, quad(.62 * s, .74 * s, .12 * s, .235 * s, .245 * s, .225 * s, (.56 * s, 1.36 * s, .12 * s, .10 * s), (.80 * s, 1.33 * s, .105 * s, .055 * s), (.10 * s, .055 * s, .042 * s), ([(-.09 * s, 0, -.05 * s), (-.12 * s, 0, -.18 * s)], [.06 * s, .06 * s, .04 * s]), ears=ear(.52 * s, 1.44 * s, .055 * s, .0, .02 * s, .11 * s, .026 * s), hextra=[((.55 * s, 0, 1.44 * s), (.62 * s, 0, 1.44 * s), .085 * s, .06 * s)], toe=(.04 * s, .03 * s)), col, tuple(c * .8 for c in col), (.665 * s, .083 * s, 1.385 * s), .02 * s, .035, (lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - .72 * s) * 12, 0, 1) * .5, tuple(c * .5 for c in col)), h=.018, k=.03, bump=(.010, 24), speed=.7, hip=.74 * s, **kw)
wool("alpaca", (206, 188, 160)); wool("alpaca2", (104, 66, 42), .97)
gt = lambda s: ([(-.06 * s, 0, .07 * s), (-.12 * s, 0, .10 * s)], [.028 * s, .03 * s, .014 * s])
def goat(name, s, col, patch, horn=1.): 
    X = [((.60 * s, w * .035 * s, .86 * s), (.52 * s, w * .06 * s, (.86 + .12 * horn) * s), .021 * s, .015 * s) for w in (1, -1)] + [((.52 * s, w * .06 * s, (.86 + .12 * horn) * s), (.42 * s, w * .09 * s, (.86 + .15 * horn) * s), .015 * s, .006 * s) for w in (1, -1)] + [((.74 * s, 0, .70 * s), (.73 * s, 0, .60 * s), .024 * s, .008 * s)]
    hoofed(name, quad(.55 * s, .50 * s, .095 * s, .165 * s, .195 * s, .15 * s, (.58 * s, .78 * s, .10 * s, .075 * s), (.80 * s, .72 * s, .075 * s, .036 * s), (.07 * s, .034 * s, .032 * s), gt(s), ears=ear(.57 * s, .80 * s, .06 * s, -.02 * s, .10 * s, -.02 * s, .022 * s), hextra=X, toe=(.03 * s, .022 * s)), col, tuple(c * .85 for c in col), (.665 * s, .062 * s, .795 * s), .014 * s, .045 * s, (lambda p, n, nm: np.clip((noise(p + 3.1, 3.2) + .05) * 6, 0, 1) * (nm != "head"), patch), (lambda p, n, nm: (nm == "head") * np.clip((p[:, 2] - .875 * s) * 60, 0, 1), (70, 62, 52)), h=.013, k=.016 * s, bump=(.0028, 40), speed=.8, hip=.5 * s)
goat("goat", 1.05, (214, 206, 192), (120, 74, 42)); goat("goat2", .85, (54, 46, 42), (196, 188, 176), .8)
hoofed("donkey", quad(.86, .80, .14, .25, .29, .24, (.90, 1.20, .17, .115), (1.28, 1.04, .12, .072), (.115, .055, .05), ([(-.08, 0, -.20), (-.10, 0, -.42), (-.11, 0, -.58)], [.032, .022, .045, .02]), ears=ear(.88, 1.28, .05, -.05, .045, .24, .036), hextra=[((1.2, 0, 1.05), (1.28, 0, 1.0), .07, .06)], toe=(.04, .042)), (122, 112, 104), (206, 200, 190), (1.03, .098, 1.205), .022, .06, (lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - 1.17) * 12, 0, 1), (212, 206, 198)), (lambda p, n, nm: (nm == "body") * np.clip((.022 - np.minimum(np.abs(p[:, 1]), np.abs(p[:, 0] - .40))) * 90, 0, 1) * (n[:, 2] > -.1) + (nm in ("neck",)) * np.clip((n[:, 2] - .55) * 5, 0, 1) + (nm == "tail2"), (44, 36, 32)), h=.018, k=.026, bump=(.003, 30), speed=.8, hip=.8)
hoofed("pig", quad(.72, .42, .13, .235, .27, .24, (.62, .56, .20, .16), (.92, .42, .15, .062), (.105, .05, .042), ([(-.05, 0, .03), (-.07, .03, .07)], [.016, .013, .009]), ears=ear(.64, .67, .08, .10, .03, .03, .045), hextra=[((.92, 0, .42), (.945, 0, .415), .064, .062)], toe=(.03, .03)), (206, 140, 122), (196, 130, 114), (.775, .098, .565), .014, .045, (lambda p, n, nm: np.clip((noise(p + 1.7, 3.4) - .55) * 6, 0, 1), (46, 38, 36)), h=.016, k=.03, bump=(.002, 30), speed=.7, hip=.42)
# ---------------------------------------------------------------- small animals with long tails
def small(name, s, col, belly, tail, nose, ears, lay, legs=(.052, .03, .026), er=.011, body=(.095, .105, .10), hip=.24, eye=None, hd=(.42, .40, .062, .022), nz=.36, bump=(.004, 45), **kw):
    q = lambda t: tuple(v * s for v in t); P = quad(.40 * s, hip * s, .062 * s, body[0] * s, body[1] * s, body[2] * s, (hd[0] * s, hd[1] * s, .068 * s, .056 * s), (nose * s, nz * s, hd[2] * s, hd[3] * s), q(legs), ([q(t) for t in tail[0]], [r * s for r in tail[1]]), ears=[(q(a), q(b), r1 * s, r2 * s) for a, b, r1, r2 in ears], toe=(.03 * s, .018 * s), hock=.36)
    animal(name, P, paint(col, (lambda p, n, nm: (nm in ("body", "neck")) * np.clip((-n[:, 2] - .3) * 2, 0, 1), belly), *[(lambda p, n, nm, w=w: w(p / s, n, nm), c) for w, c in lay], (near(q(eye), er * s), BLK), (near((nose * s + hd[3] * s * .8, 0, nz * s + .006 * s), .016 * s), BLK)), .009 * s ** .5, .013 * s, bump=(bump[0] * s, bump[1] / s), hip=hip * s, **kw)
E2 = lambda x, y, z, dz, r: [((x, w * y, z), (x - .01, w * (y + .008), z + dz), r, r * .7) for w in (1, -1)]
ring_ = lambda p, n, nm: nm.startswith("tail") * np.clip(np.sin((p[:, 2] - p[:, 0] * .5) * 62) * 3, 0, 1)
small("coati", 1.25, (122, 74, 42), (176, 130, 84), ([(-.05, 0, .10), (-.07, 0, .25), (-.05, 0, .40), (.0, 0, .52)], [.036, .036, .032, .026, .014]), .63, E2(.40, .048, .435, .018, .017), [(ring_, (52, 34, 24)), (lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - .47) * 25, 0, 1), (62, 44, 34)), (lambda p, n, nm: near((.475, .045, .425), .02)(p, n, nm) + near((.475, .040, .375), .02)(p, n, nm), (226, 218, 204)), (lambda p, n, nm: (nm.endswith("2") and nm[0] in "fh") * np.clip((.11 - p[:, 2]) * 20, 0, 1), (40, 28, 22))], eye=(.478, .044, .403), hd=(.42, .40, .062, .017), nz=.355, speed=.9)
small("skunk", 1.15, (16, 15, 15), (18, 17, 17), ([(-.04, 0, .10), (-.09, 0, .24), (-.16, 0, .36), (-.27, 0, .42)], [.04, .07, .092, .085, .02]), .55, E2(.40, .042, .385, .012, .016), [(lambda p, n, nm: (nm in ("body", "neck")) * np.clip((.035 - np.abs(np.abs(p[:, 1]) - .048)) * 60, 0, 1) * np.clip((n[:, 2] - .05) * 5, 0, 1) + (nm == "neck") * np.clip((n[:, 2] - .5) * 5, 0, 1) + (nm == "head") * np.clip((.012 - np.abs(p[:, 1])) * 200, 0, 1) * (n[:, 2] > .2) + nm.startswith("tail") * np.clip((noise(p, 14) + .3) * 2, 0, 1) * (p[:, 2] > .30), (232, 230, 224))], eye=(.462, .044, .372), hd=(.41, .36, .06, .024), nz=.325, hip=.19, body=(.095, .115, .115), bump=(.008, 30), speed=.6)
small("monkey", 1.2, (126, 96, 62), (196, 176, 146), ([(-.07, 0, .06), (-.12, 0, .20), (-.12, 0, .36), (-.04, 0, .46), (.03, 0, .42)], [.022, .019, .017, .015, .013, .011]), .508, E2(.415, .072, .445, .006, .021), [(lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - .474) * 40, 0, 1) * np.clip((.478 - p[:, 2]) * 60, 0, 1), (206, 158, 128)), (lambda p, n, nm: (nm == "head") * np.clip((p[:, 2] - .483) * 50, 0, 1), (44, 32, 24)), (lambda p, n, nm: (nm.endswith("2") and nm[0] in "fh") * np.clip((.05 - p[:, 2]) * 30, 0, 1), (60, 44, 36))], eye=(.487, .030, .455), er=.0095, hd=(.42, .445, .078, .036), nz=.43, hip=.30, body=(.09, .085, .085), legs=(.045, .027, .022), speed=1.)
# ---------------------------------------------------------------- birds and kangaroo: two legs
def bird(name, s, col, ncol, neck=1., **kw):
    z = .92 * s; hz = (1.22 + .42 * neck) * s; P = [("body", -1, (0, 0, z), [((.20 * s, 0, z + .03 * s), (-.12 * s, 0, z + .06 * s), .20 * s, .25 * s), ((-.12 * s, 0, z + .04 * s), (-.42 * s, 0, z - .12 * s), .24 * s, .09 * s)]), ("neck", 0, (.30 * s, 0, z + .10 * s), [((.24 * s, 0, z + .06 * s), (.40 * s, 0, z + .22 * s), .11 * s, .07 * s), ((.40 * s, 0, z + .22 * s), (.43 * s, 0, hz), .062 * s, .038 * s)]), ("head", 1, (.43 * s, 0, hz), [((.43 * s, 0, hz), (.48 * s, 0, hz + .025 * s), .052 * s, .05 * s), ((.50 * s, 0, hz + .015 * s), (.61 * s, 0, hz - .005 * s), .028 * s, .011 * s, (1.3, .8))])]
    for n, w in (("hl", 1), ("hr", -1)): y = w * .10 * s; P += [(n, 0, (-.04 * s, y, z - .08 * s), [((-.04 * s, y, z - .08 * s), (.06 * s, y, .62 * s), .11 * s, .07 * s), ((.06 * s, y, .62 * s), (-.05 * s, y, .44 * s), .055 * s, .03 * s)], .02), (n + "2", len(P), (-.05 * s, y, .44 * s), [((-.05 * s, y, .44 * s), (.0, y, .04 * s), .028 * s, .021 * s)] + [((.0, y, .025 * s), (.13 * s * np.cos(t), y + .13 * s * np.sin(t), .015 * s), .02 * s, .012 * s) for t in (-.5, 0, .5)], .006)]
    animal(name, P, paint(col, (lambda p, n, nm: (nm == "neck") * np.clip((p[:, 2] - z - .2 * s) * 6, 0, 1) + (nm == "head"), ncol), (lambda p, n, nm: float(nm.endswith("2")) + (nm in ("hl", "hr")) * np.clip((.60 * s - p[:, 2]) * 20, 0, 1), (104, 92, 78)), (lambda p, n, nm: (nm == "head") * np.clip((p[:, 0] - .515 * s) * 50, 0, 1), (60, 54, 48)), (near((.485 * s, .047 * s, hz + .035 * s), .017 * s), (180, 90, 20)), (near((.49 * s, .05 * s, hz + .035 * s), .011 * s), BLK)), .015, .022, bump=(.012, 26), kind="bird", hip=.84 * s, speed=1., **kw)
bird("emu", 1.05, (74, 58, 44), (52, 62, 74)); bird("rhea", .86, (128, 120, 110), (142, 134, 122), .9)
z = .60; P = [("body", -1, (0, 0, z), [((-.02, 0, .58), (.10, 0, .84), .20, .155, (.85, 1)), ((.10, 0, .84), (.20, 0, 1.06), .15, .10, (.9, 1))]), ("neck", 0, (.20, 0, 1.06), [((.19, 0, 1.04), (.27, 0, 1.24), .095, .062)]), ("head", 1, (.27, 0, 1.24), [((.27, 0, 1.26), (.33, 0, 1.26), .072, .064), ((.33, 0, 1.25), (.47, 0, 1.20), .054, .028)] + [((.25, w * .04, 1.31), (.22, w * .075, 1.47), .03, .016) for w in (1, -1)])]
for n, w in (("fl", 1), ("fr", -1)): P += [(n, 0, (.20, w * .10, .99), [((.20, w * .10, .99), (.25, w * .12, .84), .042, .028)], .01), (n + "2", len(P), (.25, w * .12, .84), [((.25, w * .12, .84), (.35, w * .11, .74), .025, .02), ((.35, w * .11, .74), (.38, w * .11, .71), .022, .012)], .008)]
for n, w in (("hl", 1), ("hr", -1)): P += [(n, 0, (-.05, w * .13, .56), [((-.05, w * .13, .56), (.14, w * .16, .40), .15, .085, (.75, 1)), ((.14, w * .16, .40), (-.10, w * .15, .10), .062, .03)], .03), (n + "2", len(P), (-.10, w * .15, .10), [((-.10, w * .15, .06), (.10, w * .15, .035), .036, .034), ((.10, w * .15, .035), (.24, w * .15, .025), .032, .018)], .01)]
P += [("tail", 0, (-.16, 0, .50), [((-.12, 0, .52), (-.38, 0, .27), .11, .07)], .02), ("tail2", len(P), (-.38, 0, .27), [((-.38, 0, .27), (-.66, 0, .07), .068, .042), ((-.66, 0, .07), (-1.0, 0, .035), .04, .02)], .015)]
animal("kangaroo", P, paint((146, 92, 60), (lambda p, n, nm: (nm in ("body", "neck")) * np.clip((n[:, 0] - n[:, 2] * .3 - .45) * 3, 0, 1), (206, 178, 150)), (lambda p, n, nm: (nm in ("fl2", "fr2", "hl2", "hr2")) * np.clip((p[:, 0] - (.10 if nm[0] == "h" else .33)) * 12, 0, 1), (48, 36, 30)), (near((.355, .054, 1.275), .015), BLK), (near((.495, 0, 1.205), .022), BLK)), .015, .024, bump=(.003, 34), kind="hop", hip=.56, speed=2.2)

OUT.mkdir(parents=True, exist_ok=True); lin = lambda c: np.where(c / 255 <= .04045, c / 255 / 12.92, ((c / 255 + .055) / 1.055) ** 2.4) * 255; H, B, off = [], [], 0
def put(a):
    global off
    b = a.tobytes(); B.append(b); o = off; off += len(b); return o
for name, O, kw in SP:
    H.append(dict(name=name, **{k: v for k, v in kw.items()}, parts=[dict(name=nm, parent=par, pivot=[round(float(v), 4) for v in piv], nv=len(V), ni=F.size, p=put(V.astype("<f4")), n=put(N.astype("<f4")), c=put(np.c_[lin(C), np.zeros(len(C))].round().astype("u1")), i=put(F.astype("<u4"))) for nm, par, piv, V, N, C, F in O]))
j = json.dumps(H).encode(); j += b" " * (-len(j) % 4); (OUT / "animals.bin").write_bytes(b"DKA1" + np.uint32(len(j)).tobytes() + j + b"".join(B)); print(f"{(OUT / 'animals.bin').stat().st_size / 1e6:.1f} MB")
if len(sys.argv) > 1:   # quick look at all of them, from the side and from in front
    from PIL import Image
    S = 330; n = len(SP); cols = 4; im = np.full(((n + cols - 1) // cols * S, cols * S * 2, 3), (150, 170, 190), float)
    for t, (name, O, kw) in enumerate(SP):
        V = np.concatenate([o[3] + A(o[2]) for o in O]); N = np.concatenate([o[4] for o in O]); C = np.concatenate([o[5] for o in O]); F = np.concatenate([o[6] + k for o, k in zip(O, np.cumsum([0] + [len(o[3]) for o in O]))]); lo, hi = V.min(0), V.max(0); sc = S * .92 / max(hi - lo); mid = (lo + hi) / 2
        for vw, yaw in enumerate((-.25, -1.25)):
            c, s = np.cos(yaw), np.sin(yaw); q = V - mid; x = q[:, 0] * c - q[:, 1] * s; d = q[:, 0] * s + q[:, 1] * c; nx, nd = N[:, 0] * c - N[:, 1] * s, N[:, 0] * s + N[:, 1] * c; sh = np.clip(.45 + .5 * (N[:, 2] * .6 - nd * .7 + nx * .3), .12, 1.15); T = F; u = np.random.default_rng(0).dirichlet((1, 1, 1), 24)
            X = np.concatenate([(x[T] * w).sum(1) for w in u]); Z = np.concatenate([(q[:, 2][T] * w).sum(1) for w in u]); DD = np.concatenate([(d[T] * w).sum(1) for w in u]); K = np.concatenate([((C * sh[:, None])[T] * w[None, :, None]).sum(1) for w in u]); o = np.argsort(-DD); px = (X[o] * sc + S / 2).astype(int); py = (S / 2 - Z[o] * sc).astype(int); im[t // cols * S + np.clip(py, 0, S - 1), (t % cols * 2 + vw) * S + np.clip(px, 0, S - 1)] = K[o]
    Image.fromarray(np.clip(im, 0, 255).astype("u1")).save(sys.argv[1], quality=88)
