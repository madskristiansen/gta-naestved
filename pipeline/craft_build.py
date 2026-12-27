"""Own 3D models (no outside sources): a four-seat high-wing aeroplane, three boats, a hangar and a windsock. Mesh axes: x forward, y up, z right, metres.
Aeroplane origin = centre of gravity, 1.17 m over the ground. Boat origin = middle of the waterline. Run: python -I craft_build.py <out dir>"""
import json, os, sys, math, numpy as np
out = sys.argv[1]; os.makedirs(out, exist_ok=True); MESH = {}
class M:
    def __init__(s, name): s.t = {}; MESH[name] = s
    def tri(s, slot, T): s.t.setdefault(slot, []).append(np.asarray(T, float).reshape(-1, 3, 3))
    def quads(s, slot, G, flip=False):
        """G: (n, m, 3) grid of points -> surface; slot may be a function of the quad's centre."""
        G = np.asarray(G, float); a, b, c, d = G[:-1, :-1], G[1:, :-1], G[1:, 1:], G[:-1, 1:]; T = np.concatenate([np.stack([a, b, c], 2).reshape(-1, 3, 3), np.stack([a, c, d], 2).reshape(-1, 3, 3)])
        if flip: T = T[:, ::-1]
        if callable(slot):
            C = np.concatenate([((a + b + c + d) / 4).reshape(-1, 3)] * 2); k = np.array([slot(q) for q in C])
            for u in set(k): s.tri(u, T[k == u])
        else: s.tri(slot, T)
    def fan(s, slot, R, flip=False):
        R = np.asarray(R, float); c = R.mean(0); T = np.array([[c, R[i], R[(i + 1) % len(R)]] for i in range(len(R))]); s.tri(slot, T[:, ::-1] if flip else T)
    def box(s, slot, c, h, rot=None):
        c, h = np.array(c, float), np.array(h, float)
        for ax in range(3):
            for sg in (1, -1):
                u, v = np.zeros(3), np.zeros(3); u[(ax + 1) % 3] = h[(ax + 1) % 3]; v[(ax + 2) % 3] = h[(ax + 2) % 3]; n = np.zeros(3); n[ax] = h[ax] * sg; q = np.array([n - u - v, n + u - v, n + u + v, n - u + v])
                if sg < 0: q = q[::-1]
                if rot is not None: q = q @ np.asarray(rot).T
                q = q + c; s.tri(slot, [q[0], q[1], q[2], q[0], q[2], q[3]])
    def tube(s, slot, a, b, r0, r1=None, n=12, flat=1.):
        a, b = np.array(a, float), np.array(b, float); r1 = r0 if r1 is None else r1; w = (b - a) / np.linalg.norm(b - a); u = np.cross(w, [0, 0, 1.] if abs(w[2]) < .9 else [0, 1., 0]); u /= np.linalg.norm(u); v = np.cross(w, u); A = np.linspace(0, 2 * np.pi, n + 1); C = np.cos(A)[:, None] * u + np.sin(A)[:, None] * v * flat
        s.quads(slot, np.stack([a + C * r0, b + C * r1]), flip=True); s.fan(slot, (a + C * r0)[:-1], flip=True); s.fan(slot, (b + C * r1)[:-1])
def ring(x, w, yb, yt, n=40, p=2.6):
    A = np.linspace(0, 2 * np.pi, n + 1); c, s = np.cos(A), np.sin(A); return np.stack([np.full(n + 1, x), (yb + yt) / 2 + (yt - yb) / 2 * np.sign(s) * np.abs(s) ** (2 / p), w * np.sign(c) * np.abs(c) ** (2 / p)], 1)
def foil(n=14, t=.12, m=.02, p=.4):
    x = (1 - np.cos(np.linspace(0, np.pi, n))) / 2; y = 5 * t * (.2969 * np.sqrt(x) - .126 * x - .3516 * x ** 2 + .2843 * x ** 3 - .1036 * x ** 4); c = np.where(x < p, m / p ** 2 * (2 * p * x - x ** 2), m / (1 - p) ** 2 * (1 - 2 * p + 2 * p * x - x ** 2)) if m else 0 * x
    return np.concatenate([np.stack([x, c + y], 1)[::-1], np.stack([x, c - y], 1)[1:]])
def wing(m, slot, st, t=.12, camber=.02, up=(0, 1, 0)):
    """st: list of (leading edge point, chord); thickness along `up`"""
    F = foil(t=t, m=camber); up = np.array(up, float); G = np.array([[np.array(le) + np.array([-c * q[0], 0, 0]) + up * c * q[1] for q in F] for le, c in st]); s = np.cross(G[1, 5] - G[0, 5], G[0, 6] - G[0, 5]) @ up < 0
    m.quads(slot, G, flip=bool(s)); m.fan(slot, G[-1], flip=bool(s)); m.fan(slot, G[0], flip=not s)
# ---------------------------------------------------------------- aeroplane
P = M("Plane"); S = [(2.12, .24, -.24, .12), (2.02, .36, -.36, .22), (1.75, .47, -.45, .29), (1.35, .53, -.5, .33), (.98, .55, -.52, .36), (.72, .56, -.53, .60), (.42, .57, -.54, .88), (.25, .57, -.54, .95), (-.2, .57, -.54, .97), (-.75, .56, -.53, .97), (-1.25, .52, -.50, .94), (-1.7, .46, -.43, .84), (-2.15, .38, -.33, .62), (-2.6, .32, -.25, .50), (-3.5, .22, -.09, .40), (-4.5, .13, .06, .35), (-5.3, .05, .17, .31)]
xs = np.interp(np.linspace(0, len(S) - 1, 90), np.arange(len(S)), [s[0] for s in S]); I = lambda k: np.interp(-xs, [-s[0] for s in S], [s[k] for s in S]); G = np.array([ring(x, w, b, t, 110) for x, w, b, t in zip(xs, I(1), I(2), I(3))])
def skin(q):
    x, y, z = q; posts = any(abs(x - k) < .045 for k in (.36, -.62, -1.42))
    if .30 < x < .95 and y > .40 and not (abs(abs(z) - .53) < .02): return "PGlass"
    if -1.95 < x <= .30 and .36 < y < .84 and not posts and abs(z) > .2: return "PGlass"
    if x > 1.99: return "Dark" if abs(z) > .12 and -.14 < y < .1 else "White"
    b = -.02 + max(0, -x - 1.5) * .07; return "Blue" if b - .09 < y < b + .07 else "Red" if b - .15 < y < b - .1 else "White"
P.quads(skin, G, flip=True); P.fan("White", G[0][:-1], flip=True); P.fan("White", G[-1][:-1])
for s in (1, -1):
    wing(P, "White", [((.62, .98, 0), 1.63), ((.62, 1.03, s * 2.6), 1.63), ((.42, 1.10, s * 5.35), 1.13)]); wing(P, "Red", [((.42, 1.10, s * 5.35), 1.13), ((.36, 1.115, s * 5.5), .95)])
    P.tube("White", (.10, -.40, s * .54), (.18, .99, s * 2.55), .055, n=10, flat=.45); wing(P, "White", [((-4.35, .27, s * .06), 1.0), ((-4.62, .29, s * 1.72), .66)], t=.09, camber=0)
    P.tube("White", (-.42, -.45, s * .45), (-.45, -.98, s * 1.22), .05, .035, flat=.6); P.tube("Rubber", (-.45, -.98, s * 1.20), (-.45, -.98, s * 1.36), .19, n=24); P.tube("Metal", (-.45, -.98, s * 1.195), (-.45, -.98, s * 1.365), .085, n=16)
    P.box("Dark", (.02, -.12, s * .27), (.24, .06, .22)); P.box("Dark", (-.24, .18, s * .27), (.06, .32, .21)); P.box("Dark", (-1.0, -.12, s * .24), (.22, .06, .22)); P.box("Dark", (-1.24, .16, s * .23), (.05, .28, .2)); P.tube("Dark", (.72, .1, s * .27), (.5, .12, s * .27), .015); P.tube("Dark", (.5, .02, s * .27), (.5, .22, s * .27), .02); P.tube("Red" if s < 0 else "Green", (.30, 1.115, s * 5.44), (.38, 1.115, s * 5.52), .04)
wing(P, "White", [((-3.6, .36, 0), 1.75), ((-4.1, .62, 0), 1.22), ((-4.75, 1.62, 0), .68)], t=.09, camber=0, up=(0, 0, 1)); wing(P, "Blue", [((-4.53, 1.28, 0), .87), ((-4.75, 1.625, 0), .69)], t=.1, camber=0, up=(0, 0, 1))
P.box("Dark", (.80, .22, 0), (.06, .16, .50))
for i in range(6): P.tube("White", (.738, .28 - .16 * (i // 3), (i % 3 - 1) * .13 - .25), (.734, .28 - .16 * (i // 3), (i % 3 - 1) * .13 - .25), .052, n=20); P.tube("Black", (.734, .28 - .16 * (i // 3), (i % 3 - 1) * .13 - .25), (.731, .28 - .16 * (i // 3), (i % 3 - 1) * .13 - .25), .046, n=20); P.box("White", (.730, .295 - .16 * (i // 3), (i % 3 - 1) * .13 - .25), (.002, .018, .004))
P.tube("White", (1.42, -.42, 0), (1.52, -.98, 0), .045, .035); P.tube("Rubber", (1.52, -1.0, -.075), (1.52, -1.0, .075), .17, n=24); P.tube("Metal", (1.52, -1.0, -.08), (1.52, -1.0, .08), .075, n=16)
Q = M("Prop"); A = np.linspace(0, 1, 8); Q.quads("White", np.array([ring(.28 * a, max(.001, .15 * math.sqrt(1 - a * a)), -max(.001, .15 * math.sqrt(1 - a * a)), max(.001, .15 * math.sqrt(1 - a * a)), 24, 2) for a in A]))
for s in (1, -1):
    G = []
    for r in np.linspace(.1, .95, 12):
        c = .13 * (1 - .35 * (r / .95) ** 3); th = math.atan2(.35, r) + .1; F = foil(8, .12, .03) - [.5, 0]; G.append([[c * (q[0] * math.sin(th) + q[1] * math.cos(th)) + .08, s * r, s * c * (q[0] * math.cos(th) - q[1] * math.sin(th))] for q in F])
    G = np.array(G); Q.quads(lambda q: "Yellow" if abs(q[1]) > .87 else "Black", G); Q.quads(lambda q: "Yellow" if abs(q[1]) > .87 else "Black", G, flip=True)
D = M("Disc"); A = np.linspace(0, 2 * np.pi, 49); R = np.stack([0 * A + .1, .95 * np.cos(A), .95 * np.sin(A)], 1)[:-1]; D.fan("Blur", R); D.fan("Blur", R, flip=True)
# ---------------------------------------------------------------- boats
def hull(m, L, B, sheer, bowrise, keel, deadrise, full, topc, botc, inset=0., floor=None, cut=1., n=36, stripe=None):
    """returns functions (half beam, sheer height) along x"""
    hb = lambda t: B / 2 * (.90 + .10 * min(1, t / .35)) * (1 - max(0., (t - full) / (1 - full)) ** 2.3); sh = lambda t: sheer + bowrise * t ** 2.2; kl = lambda t: keel + (sheer + bowrise - keel) * max(0., (t - .72) / .28) ** 2.6; ch = lambda t: min(sh(t) - .02, kl(t) + deadrise * (.55 + .45 * t) + .02)
    T = 1 - (1 - np.linspace(0, 1, n)) ** 1.35; X = lambda t: -L / 2 + L * t; G = []
    for t in T:
        b, k, c, s = hb(t), kl(t), ch(t), sh(t); w = max(k + .002, min(.06, s - .28)); py, pz = [k, c, c + .015, c + (s - c) * .4, c + (s - c) * .75, s], [0, b * .88, b * .90, b * .95, b * .99, b]
        up, lo = np.linspace(s - .2, w, 9), np.linspace(w, k, 8)
        ys = np.concatenate([[s, s - .06], up, lo[1:]]); G.append([(X(t), y, np.interp(y, py, pz)) for y in ys])
    G = np.array(G)
    for sg in (1, -1):
        H = G * [1, 1, sg]
        for a, b, c in ((0, 1, topc), (1, 2, stripe or topc), (2, 10, topc), (10, 17, botc)): m.quads(c, H[:, a:b + 1], flip=sg > 0)
        m.quads(topc, np.stack([H[0], H[0] * [1, 1, 0]]), flip=sg < 0)
    G = np.stack([G[:, 0], G[:, 0] * [1, 1, -1]], 1)
    return hb, sh, X, T, G
def rub(m, slot, G, r=.035):
    for i in range(len(G) - 1):
        for k in (0, -1): m.tube(slot, G[i, k], G[i + 1, k] + 1e-4, r, n=6)
def outboard(m, x, y, s=1.):
    m.box("Black", (x - .18 * s, y + .30 * s, 0), (.22 * s, .24 * s, .17 * s)); m.box("White", (x - .18 * s, y + .36 * s, 0), (.225 * s, .03 * s, .175 * s)); m.box("Dark", (x - .16 * s, y - .30 * s, 0), (.09 * s, .42 * s, .05 * s)); m.box("Dark", (x - .20 * s, y - .72 * s, 0), (.18 * s, .07 * s, .05 * s))
def openpart(m, hb, sh, X, t0, t1, floor, wall, deck, inner, floorc):
    T = np.linspace(t0, t1, 16); i = lambda t: max(.02, hb(t) - wall)
    for s in (1, -1): m.quads(deck, [[(X(t), sh(t), s * hb(t)) for t in T], [(X(t), sh(t), s * i(t)) for t in T]], flip=s < 0); m.quads(inner, [[(X(t), sh(t), s * i(t)) for t in T], [(X(t), floor, s * i(t)) for t in T]], flip=s < 0)
    m.quads(floorc, [[(X(t), floor, -i(t)) for t in T], [(X(t), floor, i(t)) for t in T]], flip=False)
    for t, f in ((t0, True), (t1, False)): m.quads(inner, [[(X(t), sh(t), -i(t)), (X(t), sh(t), i(t))], [(X(t), floor, -i(t)), (X(t), floor, i(t))]], flip=f)
def deck(m, slot, hb, sh, X, t0, t1): T = np.linspace(t0, t1, 24); m.quads(slot, [[(X(t), sh(t) + .05 * k * (hb(t) > .1), z * hb(t)) for t in T] for z, k in ((-1, 0), (-.5, .75), (0, 1), (.5, .75), (1, 0))])
B = M("Motorboat"); hb, sh, X, T, G = hull(B, 6.4, 2.4, .72, .28, -.42, .36, .5, "White", "Navy", stripe="Blue"); rub(B, "Black", G); deck(B, "White", hb, sh, X, .57, 1); openpart(B, hb, sh, X, .03, .57, .12, .2, "White", "White", "Teak"); deck(B, "White", hb, sh, X, 0, .03)
x = X(.60)
for s in (1, -1): B.tri("BGlass", [(x, .82, 0), (x, .82, s * .72), (x - .32, 1.30, s * .66), (x, .82, 0), (x - .32, 1.30, s * .66), (x - .32, 1.30, 0)][::s]); B.tri("BGlass", [(x, .82, s * .72), (x - .95, .78, s * 1.0), (x - .85, 1.22, s * .9), (x, .82, s * .72), (x - .85, 1.22, s * .9), (x - .32, 1.30, s * .66)][::s]); B.tube("Metal", (x - .32, 1.30, 0), (x - .32, 1.30, s * .66), .015); B.tube("Metal", (x - .32, 1.30, s * .66), (x - .85, 1.22, s * .9), .015); B.tube("Metal", (x, .82, s * .72), (x - .32, 1.30, s * .66), .015)
for s in (1, -1): B.box("White", (x - .35, .45, s * .5), (.18, .34, .32)); B.box("Cream", (x - 1.15, .42, s * .5), (.24, .08, .24)); B.box("Cream", (x - 1.38, .72, s * .5), (.05, .28, .24)); B.tube("Metal", (x - 1.15, .12, s * .5), (x - 1.15, .36, s * .5), .05); B.tube("Metal", (X(.62), sh(.62) + .34, s * hb(.62) * .9), (X(.97), sh(.97) + .30, s * .10), .014); B.tube("Metal", (X(.62), sh(.62), s * hb(.62) * .9), (X(.62), sh(.62) + .34, s * hb(.62) * .9), .014); B.tube("Metal", (X(.8), sh(.8), s * hb(.8) * .85), (X(.8), sh(.8) + .33, s * hb(.8) * .72), .014)
B.box("Cream", (X(.09), .36, 0), (.26, .22, .85)); B.tube("Black", (x - .60, .74, .5), (x - .64, .76, .5), .17, n=20); outboard(B, -3.2, .55, 1.05)
B = M("Sailboat"); hb, sh, X, T, G = hull(B, 9.2, 3.0, .92, .24, -.40, .42, .42, "White", "Navy", stripe="Navy"); rub(B, "Teak", G, .03); deck(B, "Cream", hb, sh, X, .33, 1); openpart(B, hb, sh, X, .03, .33, .42, .55, "Teak", "White", "Teak"); deck(B, "White", hb, sh, X, 0, .03)
C = np.array([[(X(t), y, z) for z, y in ((-w, sh(t)), (-w * .92, sh(t) + h), (-w * .5, sh(t) + h + .06), (0, sh(t) + h + .07), (w * .5, sh(t) + h + .06), (w * .92, sh(t) + h), (w, sh(t)))] for t, w, h in ((.34, .95, .42), (.45, .98, .42), (.58, .92, .36), (.68, .74, .26), (.74, .5, .04))]); B.quads(lambda q: "BGlassDark" if abs(q[2]) > .75 and q[0] < X(.62) and q[1] > 1.0 and abs(q[0] - X(.46)) > .12 else "White", C); B.fan("White", C[0], flip=False); B.box("Teak", (X(.336), 1.05, 0), (.02, .28, .3))
mx = X(.6); B.tube("Metal", (mx, 1.0, 0), (mx, 12.4, 0), .065, .05, n=14); B.tube("Metal", (mx, 2.0, 0), (mx - 3.4, 1.95, 0), .05, n=10); B.tube("Blue", (mx - .1, 2.17, 0), (mx - 3.3, 2.1, 0), .16, .10, n=12); B.tube("Metal", (mx, 6.8, -.7), (mx, 6.8, .7), .02, n=6); B.tube("White", (X(.985), 1.2, 0), (mx + .1, 11.6, 0), .05, .03, n=8); B.tube("Metal", (X(.01), .95, 0), (mx, 12.3, 0), .008, n=5)
for s in (1, -1):
    B.tube("Metal", (mx - .1, 1.0, s * 1.3), (mx, 6.8, s * .7), .007, n=5); B.tube("Metal", (mx, 6.8, s * .7), (mx, 12.2, 0), .007, n=5); q = [(X(t), sh(t), s * hb(t) * .96) for t in (.02, .18, .34, .5, .66, .82, .95)]
    for a, b in zip(q, q[1:]): B.tube("Metal", np.add(a, (0, .6, 0)), np.add(b, (0, .6, 0)), .007, n=5)
    for a in q: B.tube("Metal", a, np.add(a, (0, .6, 0)), .012, n=6)
wing(B, "Navy", [((.55, -.30, 0), 1.5), ((.25, -1.55, 0), 1.0)], t=.1, camber=0, up=(0, 0, 1)); wing(B, "White", [((-4.05, .1, 0), .45), ((-4.1, -1.2, 0), .32)], t=.1, camber=0, up=(0, 0, 1)); B.tube("Teak", (-4.2, .98, 0), (-3.1, 1.08, 0), .025)
B = M("Dinghy"); hb, sh, X, T, G = hull(B, 4.2, 1.7, .46, .2, -.2, .18, .4, "Teak", "White"); rub(B, "Teak", G, .03); openpart(B, hb, sh, X, .02, .93, -.02, .05, "Teak", "Cream", "Teak"); deck(B, "Teak", hb, sh, X, .93, 1)
for t in (.16, .45, .72): B.box("Teak", (X(t), .30, 0), (.14, .02, hb(t) - .06))
for s in (1, -1): B.tube("Teak", (X(.2), .36, s * .3), (X(.8), .40, s * .22), .022); B.box("Teak", (X(.84), .40, s * .21), (.22, .008, .07))
outboard(B, -2.08, .38, .62)
# ---------------------------------------------------------------- hangar (1 m deep, 1 m wide, 4 m high eaves: stretched to the mapped size) and windsock
H = M("Hangar"); n = 26; e = .006; prof = [(-.5 + (i + f) / n, e if k else 0) for i in range(n) for f, k in ((0, 0), (.3, 0), (.42, 1), (.88, 1))] + [(.5, 0)]
for s in (1, -1): H.quads("Sheet", [[(p, y, s * (.5 + o)) for p, o in prof] for y in (0, 3.2)], flip=s > 0); H.quads("RoofSheet", [[(p * 1.04, y + o * 6, s * z) for p, o in prof] for y, z in ((3.15, .53), (4.7, 0))], flip=s > 0); H.quads("RoofSheet", [[(p * 1.04, y + o * 6 - .04, s * z) for p, o in prof] for y, z in ((3.15, .53), (4.7, 0))], flip=s < 0)
for s in (1, -1): H.quads("Sheet", [[(s * (.5 + o), 0, p) for p, o in prof], [(s * (.5 + o), 3.2 + 1.45 * (1 - 2 * abs(p)), p) for p, o in prof]], flip=s < 0)
for i in range(4): H.box("Door", (.512 + .006 * (i % 2), 1.55, -.33 + i * .22), (.004, 1.55, .112))
H.box("Dark", (.516, 3.14, 0), (.008, .06, .47)); W = M("Windsock"); W.tube("White", (0, 0, 0), (0, 6, 0), .06, .04)
for i in range(5): W.tube("Orange" if i % 2 == 0 else "White", (.1 + i * .5, 5.85 - i * .10, 0), (.1 + (i + 1) * .5, 5.75 - i * .10, 0), .32 - i * .04, .28 - i * .04, n=16)
# ---------------------------------------------------------------- one 10 m cube of falling rain or snow, repeated around the camera
def drops(name, slot, n, size, seed):
    rng = np.random.default_rng(seed); W = M(name); T = []
    for c in rng.random((n, 3)) * 10 - 5:
        a = rng.random() * np.pi
        for q in (a, a + np.pi / 2): u = np.array([math.cos(q), 0, math.sin(q)]) * size[0] / 2; v = np.array([0, size[1] / 2, 0]); T += [[c - u - v, c + u - v, c + u + v], [c - u - v, c + u + v, c - u + v]]
    W.tri(slot, T)
drops("Rain", "Rain", 500, (.005, .30), 1); drops("RainHeavy", "Rain", 1600, (.006, .42), 2); drops("Snow", "Snow", 1500, (.022, .022), 3)
# ---------------------------------------------------------------- everyday traffic: own simple shapes, no brand. Origin on the ground between the axles
def vehicle(name, prof, half, belt, axles, rw, side, front, back, tumble=.13, extra=None, paint="Paint"):
    """prof: (x, top height) from nose to tail; side: x range of the side windows; front/back: x ranges of the sloping screens"""
    m = M(name); px, py = np.array(prof, float).T; xs = np.unique(np.concatenate([np.linspace(px.min(), px.max(), 170), px])); top = np.interp(xs, px, py); L0, L1 = px.min(), px.max(); G = []
    for x, t in zip(xs, top):
        e = min(x - L0, L1 - x); w = half * (1 - .16 * max(0, 1 - e / .45) ** 2.2); b = min(belt, t - .03); yb = .22 + .10 * max(0, 1 - e / .3); g = max(0, t - belt); wr = w - tumble * min(1, g / .5) * (g > .02)
        h = [(yb, 0), (yb, w * .6), (yb + .02, w * .94), (yb + .10, w * .985)] + [(yb + .1 + (b - yb - .1) * k, w * (1 + .018 * math.sin(k * math.pi))) for k in np.linspace(.08, 1, 22)] + [(b + (t - .05 - b) * k, w + (wr - w) * k) for k in np.linspace(.04, 1, 16)] + [(t - .022, wr - .035), (t - .004, wr - .10), (t, wr * .6), (t, wr * .3), (t, 0)]; h = np.array(h); G.append(np.concatenate([np.stack([np.full(len(h), x), h[:, 0], h[:, 1]], 1), np.stack([np.full(len(h) - 1, x), h[::-1][1:, 0], -h[::-1][1:, 1]], 1)]))
    def skin(q):
        x, y, z = q; t = np.interp(x, xs, top)
        for a in axles:
            if (x - a) ** 2 + (y - rw) ** 2 < (rw + .06) ** 2 and abs(z) > half * .8: return "Black"
        for a, b in (front, back):
            if a < x < b and y > belt + .02 and abs(z) < half - tumble - .02 and t - y < .06: return "GlassDark"
        if side[0] < x < side[1] and belt + .04 < y < t - .09 and abs(z) > half * .7 and not any(abs(x - c) < .04 for c in side[2:]): return "GlassDark"
        if y < .33: return "Black"
        if x > L1 - .30 and belt - .30 < y < belt - .13 and abs(z) > half * .5: return "Lamp"
        if x < L0 + .16 and belt - .28 < y < belt - .02 and abs(z) > half * .68: return "TailLamp"
        if x > L1 - .10 and .38 < y < belt - .28 and abs(z) < half * .5: return "Black"
        if x < L0 + .06 and belt - .34 < y < belt - .22 and abs(z) < .26: return "PlateWhite"
        return paint
    G = np.array(G); m.quads(skin, G, flip=False); m.fan(paint, G[0], flip=True); m.fan(paint, G[-1])
    c = np.concatenate([np.concatenate(v).reshape(-1, 3) for v in m.t.values()]); T = np.concatenate([np.concatenate(v) for v in m.t.values()]); vol = np.einsum("ij,ij->i", T[:, 0] - [0, .8, 0], np.cross(T[:, 1] - [0, .8, 0], T[:, 2] - [0, .8, 0])).sum()
    if vol < 0:
        for k in m.t: m.t[k] = [t[:, ::-1] for t in m.t[k]]
    for s in (1, -1): m.box("Black", (front[0] + .12, belt + .06, s * (half + .09)), (.05, .07, .09))
    if extra: extra(m)
vehicle("Hatch", [(-1.92, .62), (-1.90, .95), (-1.78, 1.12), (-1.40, 1.43), (-.9, 1.49), (-.1, 1.50), (.35, 1.45), (1.12, 1.0), (1.75, .86), (1.98, .74), (2.04, .5)], .87, .93, (1.24, -1.24), .31, (-1.45, .72, -.35, .42), (.36, 1.08), (-1.78, -1.42))
vehicle("Estate", [(-2.32, .6), (-2.30, .98), (-2.22, 1.12), (-1.92, 1.42), (-1.2, 1.48), (-.1, 1.48), (.38, 1.42), (1.2, .98), (1.95, .86), (2.24, .74), (2.30, .5)], .90, .93, (1.36, -1.36), .32, (-1.95, .78, -.30, .48, -1.28), (.40, 1.16), (-2.2, -1.93))
vehicle("Van", [(-2.62, .5), (-2.60, 2.10), (-2.45, 2.22), (1.2, 2.24), (1.55, 2.12), (2.12, 1.28), (2.55, 1.08), (2.70, .85), (2.74, .5)], .97, 1.18, (1.72, -1.62), .34, (.75, 1.6), (1.6, 2.08), (-9, -8), .10)
vehicle("Pickup", [(-2.66, .62), (-2.64, 1.05), (-2.58, 1.10), (-.98, 1.10), (-.93, 1.16), (-.80, 1.74), (-.55, 1.80), (.45, 1.79), (.75, 1.72), (1.42, 1.18), (2.20, 1.08), (2.52, .95), (2.60, .55)], .95, 1.10, (1.62, -1.60), .39, (-.72, .98, .12), (.78, 1.38), (-.92, -.82), .12, lambda m: [m.box("Black", (-1.80, 1.105, 0), (.72, .012, .76)), m.box("Black", (2.58, .62, 0), (.06, .10, .80)), m.box("Black", (-2.66, .58, 0), (.05, .08, .80))])
vehicle("Bus", [(-5.95, .5), (-5.93, 2.9), (-5.8, 3.02), (5.75, 3.02), (5.88, 2.9), (5.95, .5)], 1.27, 1.05, (3.2, -2.9), .48, (-5.5, 5.3, -4.1, -2.7, -1.3, .1, 1.5, 2.9, 4.3), (5.8, 5.93), (-5.92, -5.83), .06, lambda m: [m.box("GlassDark", (5.93, 1.9, 0), (.03, .75, 1.1)), m.box("Black", (5.94, 2.82, 0), (.03, .14, .9)), m.box("BusBlue", (0, .72, 1.275), (5.7, .22, .012)), m.box("BusBlue", (0, .72, -1.275), (5.7, .22, .012))], "BusYellow")
W_ = M("TWheel"); W_.tube("Rubber", (0, 0, -.10), (0, 0, .10), .31, n=36); W_.tube("Metal", (0, 0, .101), (0, 0, .106), .20, n=28)
for i in range(5): a_ = i * 2 * np.pi / 5; W_.box("Black", (.125 * math.cos(a_), .125 * math.sin(a_), .108), (.022, .045, .003), [[math.cos(a_ + .6), -math.sin(a_ + .6), 0], [math.sin(a_ + .6), math.cos(a_ + .6), 0], [0, 0, 1]])
# ---------------------------------------------------------------- the daughter's things, placed as on her (feet at 0, facing +x, 1.43 m tall)
def loft(m, slot, S, n=96, wave=0., k=26, both=False):
    """S: (height, back x, front x, half width)"""
    A = np.linspace(0, 2 * np.pi, n + 1); H = np.linspace(0, len(S) - 1, 46); I = lambda j: np.interp(H, np.arange(len(S)), [s[j] for s in S]); G = np.array([np.stack([(a + b) / 2 + (b - a) / 2 * np.cos(A) * (1 + wave * np.sin(k * A + .9 * np.sin(y * 9))), np.full(n + 1, y), w * np.sin(A) * (1 + wave * np.sin(k * A + .9 * np.sin(y * 9)))], 1) for y, a, b, w in zip(I(0), I(1), I(2), I(3))])
    m.quads(slot, G); m.quads(slot, G, flip=True); return G
def lock(m, slot, C, R, k=11, amp=.13, n=44, fl=.8):
    """A hanging bunch of hair along the points C with radii R, combed into strands."""
    t = np.linspace(0, len(C) - 1, 34); C = np.stack([np.interp(t, np.arange(len(C)), np.array(C)[:, i]) for i in range(3)], 1)
    for _ in range(3): C[1:-1] = (C[:-2] + 2 * C[1:-1] + C[2:]) / 4
    R = np.interp(t, np.arange(len(R)), R); A = np.linspace(0, 2 * np.pi, n + 1); w = np.gradient(C, axis=0); w /= np.linalg.norm(w, axis=1)[:, None]; u = np.cross(w, [1., 0, 0]); u /= np.linalg.norm(u, axis=1)[:, None]; v = np.cross(w, u); q = 1 + amp * np.sin(k * A[None] + 1.1 * np.sin(np.linspace(0, 5, 34))[:, None]) + amp * .5 * np.sin(5 * A[None] + np.linspace(0, 3, 34)[:, None])
    G = C[:, None] + (np.cos(A)[None] * q * R[:, None])[..., None] * u[:, None] + (np.sin(A)[None] * q * R[:, None] * fl)[..., None] * v[:, None]; m.quads(slot, G); m.quads(slot, G, flip=True)
HR = M("GirlHair")
for s in (1, -1): c = lambda *p: (p[0], p[1], p[2] * s); lock(HR, "HairBrown", [c(-.055, 1.388, .070), c(-.075, 1.398, .098), c(-.088, 1.375, .118), c(-.092, 1.31, .124), c(-.090, 1.23, .121), c(-.084, 1.15, .116), c(-.078, 1.09, .110)], [.016, .017, .027, .031, .028, .021, .004])
ph = np.radians(np.linspace(-66, 66, 91)); F_ = []   # fringe
for t, (rx, y, rz) in enumerate([(.012, 1.4405, .012), (.045, 1.437, .040), (.070, 1.422, .062), (.086, 1.396, .076), (.0925, 1.366, .0825), (.0945, 1.342, .0855)]): st = 1 + (.006 + .003 * t) * np.sin(ph * 34); F_.append(np.stack([-.030 + rx * np.cos(ph) * st, y - (.007 * np.abs(np.sin(ph * 17)) if t == 5 else 0) + 0 * ph, rz * np.sin(ph) * st], 1))
HR.quads("HairBrown", np.array(F_)); HR.quads("HairBrown", np.array(F_), flip=True)
for s in (1, -1): c = lambda *p: (p[0], p[1], p[2] * s); lock(HR, "HairBrown", [c(.010, 1.375, .080), c(.020, 1.33, .0885), c(.022, 1.285, .088), c(.020, 1.25, .084)], [.009, .010, .007, .002], k=5)
HB = M("GirlBand"); A = np.linspace(-1.75, 1.75, 40); arc = np.array([[.012 - .012 * math.cos(a), 1.335 + .112 * math.cos(a), .0945 * math.sin(a)] for a in A])
for a, b in zip(arc, arc[1:]): HB.tube("White", a, b, .0065, n=10)
for s in (1, -1):
    e = np.array([.006, 1.418, .060 * s]); d_ = np.array([0, .82, .52 * s]); d_ /= np.linalg.norm(d_); HB.tube("White", e, e + d_ * .046, .027, .004, n=20, flat=.45); HB.tube("Pink", e + [.0075, .004, 0], e + d_ * .034 + [.0055, 0, 0], .015, .003, n=16, flat=.4)
bow = np.array([.024, 1.428, .052])
def blob(m, slot, c, r):
    u = np.linspace(0, np.pi, 13); v = np.linspace(0, 2 * np.pi, 21); P_ = np.array([[c + np.array(r) * [math.sin(a) * math.cos(b), math.cos(a), math.sin(a) * math.sin(b)] for b in v] for a in u]); m.quads(slot, P_); m.quads(slot, P_, flip=True)
for s in (1, -1): blob(HB, "Red", bow + [0, .006 * s * -1 + .002, .024 * s], (.010, .019, .021))
blob(HB, "Red", bow + [.004, 0, 0], (.011, .011, .010))
BW = M("GirlBows")   # one lilac bow on each ponytail
for s in (1, -1):
    p_ = np.array([-.066, 1.402, .090 * s])
    for q_ in (1, -1): blob(BW, "Lilac", p_ + [.020 * q_, .012, .006 * s], (.020, .015, .009)); blob(BW, "Lilac", p_ + [.012 * q_, -.012, .012 * s], (.007, .017, .005))
    blob(BW, "Lilac", p_ + [0, .008, .010 * s], (.008, .009, .008))
KN = M("GirlKnit"); A = np.linspace(0, 2 * np.pi, 385); rb = 1 + .022 * np.sign(np.sin(A * 48)) * np.abs(np.sin(A * 48)) ** .5; Gk = np.array([np.stack([-.016 + rx * np.cos(A) * rb, np.full(len(A), y), rz * np.sin(A) * rb], 1) for y, rx, rz in ((.80, .098, .136), (.76, .112, .146), (.70, .118, .149), (.64, .122, .152), (.628, .121, .151))]); KN.quads("Knit", Gk); KN.quads("Knit", Gk, flip=True)
SK = M("GirlSkirt"); A = np.linspace(0, 2 * np.pi, 241); Hs = [(.885, 0, "Dark"), (.865, .0, "Teal"), (.80, .3, "Cloth"), (.70, .7, "Cloth"), (.60, 1., "Cloth"), (.585, 1.03, "Teal"), (.565, 1.06, "Teal")]
def sk(y, f): w = .128 + .10 * f; q = 1 + .055 * f * np.abs(((A * 18 / (2 * np.pi)) % 1) * 2 - 1); return np.stack([-.010 + (.100 + .105 * f) * np.cos(A) * q, np.full(len(A), y), w * np.sin(A) * q], 1)
for (y0, f0, _), (y1, f1, t) in zip(Hs, Hs[1:]): G = np.array([sk(y0, f0), sk(y1, f1)]); SK.quads(t, G); SK.quads(t, G, flip=True)
# ---------------------------------------------------------------- "Paddehatten", the water tower on Oestre Ringvej: 33.5 m high, 35 m wide (OSM, historiskatlas.dk). Shape judged by eye from photographs. Door towards +x
WT = M("Paddehatten"); n_ = 32; A = np.linspace(0, 2 * np.pi, n_ + 1)
def rg(r, y, k=n_): a = np.linspace(0, 2 * np.pi, k + 1); return np.stack([r * np.cos(a), np.full(k + 1, y), r * np.sin(a)], 1)
WT.quads("Concrete", np.array([rg(3.62, y, 64) for y in (-1.5, 6, 12, 18.6)])); WT.quads("Concrete", np.array([rg(3.62 + 1.75 * t ** 1.8, 18.6 + 4.2 * t, 64) for t in np.linspace(0, 1, 9)])); WT.quads("Concrete", np.array([rg(5.37, 22.8), rg(5.6, 22.95), rg(11.2, 27.1), rg(17.35, 31.75)]))
WT.quads("ConcreteLight", np.array([rg(17.35, 31.75), rg(17.5, 31.8), rg(17.5, 32.75), rg(17.2, 32.8)])); WT.quads("ConcreteLight", np.array([rg(17.2, 32.8), rg(9, 33.2), rg(.01, 33.5)]))
for i in range(n_):   # ribs between the dish's flat panels
    c, s = math.cos(A[i]), math.sin(A[i]); WT.tube("Concrete", (5.6 * c, 22.93, 5.6 * s), (17.35 * c, 31.73, 17.35 * s), .07, n=6)
WT.tube("Metal", (0, 18.2, 0), (0, 18.35, 0), 3.70, n=48)
for i in range(10): a_ = .5 + i * .62; c, s = math.cos(a_), math.sin(a_); WT.box("White", (3.86 * c, 18.9, 3.86 * s), (.09, .75, .13), [[c, 0, -s], [0, 1, 0], [s, 0, c]])
for y in (4.9, 7.9, 10.7, 13.4, 15.9, 18.0): WT.box("GlassDark", (3.60, y, 0), (.05, .52, .13))
WT.box("White", (3.60, 1.15, 0), (.08, 1.15, .62)); WT.box("Dark", (3.63, 1.12, 0), (.07, .95, .48))
# ---------------------------------------------------------------- write
def smooth(T, deg=38):
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); a = np.linalg.norm(n, axis=1); k = a > 1e-10; T, n, a = T[k], n[k], a[k]; u = n / a[:, None]; K = np.round(T.reshape(-1, 3) * 2000).astype(int); _, inv = np.unique(K, axis=0, return_inverse=True); inv = inv.ravel(); f = np.repeat(np.arange(len(T)), 3); o = np.argsort(inv, kind="stable"); N = np.zeros((len(inv), 3)); cut = np.flatnonzero(np.diff(inv[o])) + 1; c = math.cos(math.radians(deg))
    for g in np.split(o, cut): q = f[g]; d = u[q] @ u[q].T > c; N[g] = d @ n[q]
    return T, N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-12)
bb = bytearray(); J = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": []}], "nodes": [], "meshes": [], "materials": [], "accessors": [], "bufferViews": []}; mi = {}
def put(a, t, k, tgt):
    while len(bb) % 4: bb.append(0)
    J["bufferViews"].append({"buffer": 0, "byteOffset": len(bb), "byteLength": a.nbytes, "target": tgt}); bb.extend(a.tobytes()); q = {"bufferView": len(J["bufferViews"]) - 1, "componentType": t, "count": len(a), "type": k}
    if k == "VEC3": q["min"], q["max"] = a.min(0).tolist(), a.max(0).tolist()
    J["accessors"].append(q); return len(J["accessors"]) - 1
for nm, m in MESH.items():
    for s in [k for k in m.t if k == "BGlass"]: m.t[s] += [t[:, ::-1] for t in m.t[s]]
    names = sorted(m.t); parts = [np.concatenate(m.t[s]) for s in names]; T, N = smooth(np.concatenate(parts)); own = np.concatenate([np.full(len(p), i) for i, p in enumerate(parts)]); q = np.concatenate(parts); own = own[np.linalg.norm(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]), axis=1) > 1e-10]; pr = []; N = N.reshape(-1, 3, 3)
    for i, s in enumerate(names):
        P3 = T[own == i].reshape(-1, 3).astype("<f4"); N3 = N[own == i].reshape(-1, 3).astype("<f4")
        if s not in mi: mi[s] = len(mi); J["materials"].append({"name": s})
        pr.append({"attributes": {"POSITION": put(P3, 5126, "VEC3", 34962), "NORMAL": put(N3, 5126, "VEC3", 34962), "TEXCOORD_0": put(P3[:, [0, 1]].copy(), 5126, "VEC2", 34962)}, "indices": put(np.arange(len(P3), dtype="<u4"), 5125, "SCALAR", 34963), "material": mi[s]})
    print(f"{nm:10} {len(T):6} tris", T.reshape(-1, 3).min(0).round(2), T.reshape(-1, 3).max(0).round(2), names); J["nodes"].append({"name": "DK_" + nm, "mesh": len(J["meshes"])}); J["scenes"][0]["nodes"].append(len(J["nodes"]) - 1); J["meshes"].append({"name": "DK_" + nm, "primitives": pr})
while len(bb) % 4: bb.append(0)
J["buffers"] = [{"byteLength": len(bb)}]; j = json.dumps(J).encode(); j += b" " * (-len(j) % 4)
with open(out + "/craft.glb", "wb") as f: f.write(b"glTF" + np.array([2, 28 + len(j) + len(bb), len(j)], "<u4").tobytes() + b"JSON" + j + np.array([len(bb)], "<u4").tobytes() + b"BIN\0" + bytes(bb))
if len(sys.argv) > 2:   # preview with backfaces dropped, so wrong windings show as holes
    from PIL import Image
    COL = dict(White=(235, 235, 235), Blue=(30, 70, 170), Navy=(20, 30, 70), Red=(190, 30, 30), Dark=(60, 60, 62), Black=(30, 30, 30), Rubber=(35, 35, 35), Metal=(170, 170, 175), PGlass=(110, 150, 170), BGlass=(120, 160, 180), BGlassDark=(30, 40, 50), Teak=(160, 110, 60), Cream=(225, 215, 190), Yellow=(230, 200, 30), Green=(30, 160, 60), Sheet=(120, 140, 125), RoofSheet=(110, 112, 115), Door=(90, 110, 95), Orange=(235, 110, 20), Blur=(200, 200, 200), Paint=(150, 40, 45), GlassDark=(25, 35, 42), Lamp=(240, 240, 235), TailLamp=(200, 20, 20), Concrete=(150, 146, 138), ConcreteLight=(172, 169, 162), Lilac=(195, 160, 205), Knit=(215, 205, 190), HairBrown=(95, 58, 34), Pink=(235, 150, 170), Teal=(40, 175, 170), Cloth=(35, 35, 40), PlateWhite=(240, 240, 240), BusYellow=(240, 190, 20), BusBlue=(20, 60, 140)); rng = np.random.default_rng(1); C = Image.new("RGB", (1800, 1200)); k = 0
    for nm in ("GirlHair", "GirlBows", "GirlKnit", "GirlBand", "GirlSkirt", "Hatch"):
        m = MESH[nm]; V = []; c = []; d = np.array([.62, .38, .68]) if nm != "Prop" else np.array([.8, .1, .5]); d = d / np.linalg.norm(d); r = np.cross([0, 1, 0], d); r /= np.linalg.norm(r); u = np.cross(d, r); sc = np.array([10, 1, 10]) if nm == "Hangar" else 1
        for s in m.t:
            T = np.concatenate(m.t[s]) * sc; n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0]); a = np.linalg.norm(n, axis=1); f = (n @ d > 0) & (a > 1e-9); T, n, a = T[f], n[f] / a[f][:, None], a[f] / 2; K = rng.poisson(a / a.sum() * 4e5 if a.sum() else a) + 3; i = np.repeat(np.arange(len(T)), K); w = rng.random((len(i), 2)); g = w.sum(1) > 1; w[g] = 1 - w[g]; V.append(T[i, 0] + w[:, :1] * (T[i, 1] - T[i, 0]) + w[:, 1:] * (T[i, 2] - T[i, 0])); c.append(np.array(COL[s]) * (.45 + .55 * np.clip(n[i] @ np.array([.35, .85, .4]), 0, 1))[:, None])
        V, c = np.concatenate(V), np.concatenate(c); x, y, z = V @ r, V @ u, V @ d; q = min(580 / np.ptp(x), 580 / np.ptp(y)); im = np.full((600, 600, 3), (120, 140, 160), np.uint8); o = np.argsort(z); X_, Y_ = ((x - x.min()) * q + 8).astype(int), ((y.max() - y) * q + 8).astype(int); im[Y_[o], X_[o]] = c[o]; C.paste(Image.fromarray(im), (k % 3 * 600, k // 3 * 600)); k += 1
    C.save(sys.argv[2])
