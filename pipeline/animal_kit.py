"""Tools for making animal models: soft blends of tapered capsules turned into meshes with surface nets, paint, and the file the game reads."""
import json, numpy as np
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
lin = lambda c: np.where(c / 255 <= .04045, c / 255 / 12.92, ((c / 255 + .055) / 1.055) ** 2.4) * 255
def save(file, preview=None):
    OUT.mkdir(parents=True, exist_ok=True)
    H, B, off = [], [], 0
    def put(a):
        nonlocal off
        b = a.tobytes(); B.append(b); o = off; off += len(b); return o
    for name, O, kw in SP:
        H.append(dict(name=name, **{k: v for k, v in kw.items()}, parts=[dict(name=nm, parent=par, pivot=[round(float(v), 4) for v in piv], nv=len(V), ni=F.size, p=put(V.astype("<f4")), n=put(N.astype("<f4")), c=put(np.c_[lin(C), np.zeros(len(C))].round().astype("u1")), i=put(F.astype("<u4"))) for nm, par, piv, V, N, C, F in O]))
    j = json.dumps(H).encode(); j += b" " * (-len(j) % 4); (OUT / file).write_bytes(b"DKA1" + np.uint32(len(j)).tobytes() + j + b"".join(B)); print(f"{(OUT / file).stat().st_size / 1e6:.1f} MB")
    if preview:   # quick look at all of them, from the side and from in front
        from PIL import Image
        S = 330; n = len(SP); cols = 4; im = np.full(((n + cols - 1) // cols * S, cols * S * 2, 3), (150, 170, 190), float)
        for t, (name, O, kw) in enumerate(SP):
            V = np.concatenate([o[3] + A(o[2]) for o in O]); N = np.concatenate([o[4] for o in O]); C = np.concatenate([o[5] for o in O]); F = np.concatenate([o[6] + k for o, k in zip(O, np.cumsum([0] + [len(o[3]) for o in O]))]); lo, hi = V.min(0), V.max(0); sc = S * .92 / max(hi - lo); mid = (lo + hi) / 2
            for vw, yaw in enumerate((-.25, -1.25)):
                c, s = np.cos(yaw), np.sin(yaw); q = V - mid; x = q[:, 0] * c - q[:, 1] * s; d = q[:, 0] * s + q[:, 1] * c; nx, nd = N[:, 0] * c - N[:, 1] * s, N[:, 0] * s + N[:, 1] * c; sh = np.clip(.45 + .5 * (N[:, 2] * .6 - nd * .7 + nx * .3), .12, 1.15); T = F; u = np.random.default_rng(0).dirichlet((1, 1, 1), 24)
                X = np.concatenate([(x[T] * w).sum(1) for w in u]); Z = np.concatenate([(q[:, 2][T] * w).sum(1) for w in u]); DD = np.concatenate([(d[T] * w).sum(1) for w in u]); K = np.concatenate([((C * sh[:, None])[T] * w[None, :, None]).sum(1) for w in u]); o = np.argsort(-DD); px = (X[o] * sc + S / 2).astype(int); py = (S / 2 - Z[o] * sc).astype(int); im[t // cols * S + np.clip(py, 0, S - 1), (t % cols * 2 + vw) * S + np.clip(px, 0, S - 1)] = K[o]
        Image.fromarray(np.clip(im, 0, 255).astype("u1")).save(preview, quality=88)
