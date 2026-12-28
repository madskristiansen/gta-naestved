"""Amusement parks and garden centres of a region -> data/world/regions/<name>/park.json.gz
Run: .venv/Scripts/python.exe park.py sydsj

From OpenStreetMap: ground plan of every track, canal, slide, building, pier, picnic table and the place of every ride.
From published figures (docs/SOURCES.md): heights, lengths and top speeds of the coasters, the pendulum and the tower.
Assumed: how the height runs along each track (OSM has none), which way trains go, sizes of rides without published figures.
Speeds are not assumed: they follow from gravity, rolling and air resistance along the track, plus lifts and brakes."""
import sys, json, gzip, math, numpy as np
from pyproj import Transformer
from scipy.interpolate import PchipInterpolator, CubicSpline
from scipy.ndimage import gaussian_filter1d
from shapely.geometry import LineString, Polygon, Point, box
from shapely.affinity import rotate
from shapely.ops import linemerge
from dkgeo.region import Region
from dkgeo.raster import Grid
from dkgeo.fetch import load_osm
from dkgeo.build import WORLD

r = Region.load(sys.argv[1]); T = Transformer.from_crs(4326, 25832, always_xy=True); O = {(e["type"], e["id"]): e for e in load_osm(r)}
gr = Grid(r); hg = np.load(r.cache / "hgt.npy"); H = lambda x, y: gr.sample(hg, np.atleast_1d(np.asarray(x, float)), np.atleast_1d(np.asarray(y, float)))
G9 = 9.81; DS = .5
def geo(i): return np.array([T.transform(p["lon"], p["lat"]) for p in O["way", i]["geometry"] if p])
def node(i): e = O["node", i]; return np.array(T.transform(e["lon"], e["lat"]))
def chain(ids):
    """joins ways end to end into one closed line, turning them where needed"""
    L = [geo(i) for i in ids]; P = L[0]
    if min(np.hypot(*(P[-1] - q)) for q in (L[1][0], L[1][-1])) > min(np.hypot(*(P[0] - q)) for q in (L[1][0], L[1][-1])): P = P[::-1]
    for q in L[1:]: P = np.vstack([P, (q if np.hypot(*(q[0] - P[-1])) <= np.hypot(*(q[-1] - P[-1])) else q[::-1])[1:]])
    return P
def plan(P, start, smooth=1.6, shut=True):
    """closed line -> evenly spaced smooth plan with s = 0 nearest to `start`; returns length and a function of s"""
    P = P[np.r_[True, np.hypot(*np.diff(P, axis=0).T) > .05]]
    if shut and np.hypot(*(P[0] - P[-1])) > .05: P = np.vstack([P, P[:1]])
    q = LineString(P); L = q.length; n = int(L / .5); s = np.arange(n) * L / n; X = np.array([q.interpolate(v).coords[0] for v in s]); k = smooth / (L / n); X = np.stack([gaussian_filter1d(X[:, i], k, mode="wrap" if shut else "nearest") for i in (0, 1)], 1)
    if shut: X = np.roll(X, -int(np.argmin(np.hypot(*(X - np.asarray(start)).T))), 0); X = np.vstack([X, X[:1]])
    d = np.r_[0, np.cumsum(np.hypot(*np.diff(X, axis=0).T))]; L = d[-1]; c = CubicSpline(d, X, bc_type="periodic" if shut else "natural"); return L, (lambda v: c(np.mod(v, L) if shut else np.clip(v, 0, L))), (lambda v: c(np.mod(v, L) if shut else np.clip(v, 0, L), 1))
def lift97(top, z0, base=4.5, crest=2.0, pull=9.0, over=97):
    """vertical chain lift, tight crest and a drop steeper than vertical: (along, height, pitch in degrees), starts at (0, z0) level and ends level at z1"""
    A = [(base * math.sin(math.radians(a)), z0 + base * (1 - math.cos(math.radians(a))), a) for a in np.arange(0, 90, 3)]; zc = top - crest
    A += [(base, z, 90) for z in np.arange(z0 + base, zc, .25)]; x0 = base + crest; A += [(x0 - crest * math.cos(math.radians(b)), zc + crest * math.sin(math.radians(b)), 90 - b) for b in np.arange(0, 90 + over, 4)]
    x, z, a = x0 + crest * math.sin(math.radians(over)), zc + crest * math.cos(math.radians(over)), -over; dx, dz = math.cos(math.radians(over)), -math.sin(math.radians(over)); drop = pull * (1 - math.cos(math.radians(over)))
    while z > z0 + drop: A.append((x, z, a)); x += dx * .25; z += dz * .25
    A += [(x + pull * (math.sin(math.radians(over)) - math.sin(math.radians(over - b))), z - pull * (math.cos(math.radians(over - b)) - math.cos(math.radians(over))), -(over - b)) for b in np.arange(0, over + .1, 2)]; return np.array(A)
def loop(height, z0):
    """a teardrop loop: wide at the bottom, tight at the top"""
    a = np.radians(np.arange(0, 360.1, 2)); w = ((1 + np.cos(a)) / 2) ** 1.3; R = .55 + .75 * w; x = np.r_[0, np.cumsum(R[:-1] * np.cos(a[:-1]) * np.diff(a))]; z = np.r_[0, np.cumsum(R[:-1] * np.sin(a[:-1]) * np.diff(a))]; k = height / z.max(); z -= np.linspace(0, z[-1], len(z)); return np.stack([x * k, z0 + z * k, np.degrees(a)], 1)

def track(name, kind, P, start, keys, feats=(), smooth=1.6, station=(6, 8), lift=(), vlift=2.2, mu=.009, drag=.0007, vmin=1.8, trim=(), dwell=14, trains=1, cars=1, gap=2.2, look=None, bankmax=70, const=None, datum=None, clear=.9, shift=None, sense=1, tunnel=(), seats=2, rows=1, min_cm=0, board=None, shut=True, accel=1.2, brake=3.2):
    """keys: [(part of the plan length, height over the station's ground)]; feats: [(part, kind, args)]; lift/trim: parts of the plan where a chain pulls / brakes hold a speed"""
    P = P[::-1] if sense < 0 else P; L, X, D = plan(P, start, smooth, shut); g0 = float(H(*X(0.))[0]) if datum is None else datum; keys = sorted(keys)
    if shut: keys = [k for k in keys if k[0] < 1] + [(1, keys[0][1])]
    F = PchipInterpolator([k[0] * L for k in keys], [k[1] for k in keys]); fx = np.linspace(0, L, int(L * 4) + 1); F = CubicSpline(fx, gaussian_filter1d(F(fx), 3.2 / (fx[1] - fx[0]), mode="wrap" if shut else "nearest")); B = []; u = 0.; fl = []
    for f in sorted(feats, key=lambda f: f[0]):
        a = f[0] * L; z0 = float(F(a)); q = lift97(z0=z0, **f[2]) if f[1] == "lift97" else loop(z0=z0, **f[2]); v = np.arange(u, a - .01, .25); B.append(np.stack([v, F(v), np.degrees(np.arctan(F(v, 1))), 0 * v], 1)); lat = np.linspace(-1.15, 1.15, len(q)) if f[1] == "loop" else 0 * q[:, 0]; B.append(np.column_stack([a + q[:, 0], q[:, 1], q[:, 2], lat])); u = a + q[-1, 0] + .1; fl.append((f[1], a, u))
    v = np.arange(u, L + (0 if shut else .1), .25); B.append(np.stack([v, F(v), np.degrees(np.arctan(F(v, 1))), 0 * v], 1)); B = np.vstack(B); feat = np.zeros(len(B))
    for k, a, b in fl:
        i = np.where((B[:, 0] >= a - 1e-6) & (B[:, 0] <= b + 5) & (np.abs(B[:, 2]) > 0) | (B[:, 3] != 0))[0] if k == "loop" else []
        if k == "loop":   # the sideways step of a loop is let out over the track before and after it
            for j in range(len(B)):
                if B[j, 3] == 0: d = a - B[j, 0] if j < i[0] else B[j, 0] - b; B[j, 3] = (-1.15 if j < i[0] else 1.15) * (.5 + .5 * math.cos(math.pi * min(1, max(0, d) / 14)))
    xy = X(B[:, 0]); h = D(B[:, 0]); h /= np.hypot(*h.T)[:, None]; n2 = np.stack([-h[:, 1], h[:, 0]], 1); Q = np.column_stack([xy + n2 * B[:, 3:4], g0 + B[:, 1]]); th = np.radians(B[:, 2])
    if not feats and clear is not None: Q[:, 2] = np.maximum(Q[:, 2], gaussian_filter1d(H(Q[:, 0], Q[:, 1]) + clear, 6, mode="wrap")); th = np.arctan2(np.gradient(gaussian_filter1d(Q[:, 2], 4, mode="wrap")), np.maximum(1e-6, np.hypot(np.gradient(Q[:, 0]), np.gradient(Q[:, 1])))); Q[:, 2] = gaussian_filter1d(Q[:, 2], 3, mode="wrap")
    s = np.r_[0, np.cumsum(np.linalg.norm(np.diff(Q, axis=0), axis=1))]; keep = np.r_[True, np.diff(s) > 1e-4]; Q, s, th, h, uu = Q[keep], s[keep], np.unwrap(th[keep]), h[keep], B[keep, 0]; S = s[-1] + (np.linalg.norm(Q[-1] - Q[0]) if shut else 0); n = int(round(S / DS)); si = np.arange(n + 1) * S / n
    if shut: th_end = th[0] + round((th[-1] - th[0]) / (2 * np.pi)) * 2 * np.pi; Q, s, th, h, uu = np.vstack([Q, Q[:1]]), np.r_[s, S], np.r_[th, th_end], np.vstack([h, h[:1]]), np.r_[uu, L]
    I = lambda a: np.stack([np.interp(si, s, a[:, k]) for k in range(a.shape[1])], 1); Q = I(Q); Q[:] = np.stack([gaussian_filter1d(Q[:-1, k], 1.2, mode="wrap")[np.r_[0:n, 0]] if shut else gaussian_filter1d(Q[:, k], 1.2, mode="nearest") for k in range(3)], 1); th = np.interp(si, s, th); h = I(h); h /= np.linalg.norm(h, axis=1)[:, None]; uu = np.interp(si, s, uu) / L; ds = S / n
    # speed: energy along the track, chain, brakes, and a stop in the station
    v = np.zeros(n + 1); v[0] = .4; z = Q[:, 2]; inl = lambda R_, u_: any(a <= u_ <= b for a, b in R_); st0, st1 = station; vd = lambda R_, u_: next(q[2] for q in R_ if q[0] <= u_ <= q[1])
    if const: v[:] = const; v = np.minimum(v, np.minimum(np.sqrt(.3 + 2 * .7 * si), np.sqrt(.3 + 2 * .7 * (S - si))) if dwell else v)
    else:
        for i in range(1, n + 1):
            e = v[i - 1] ** 2 - 2 * G9 * (z[i] - z[i - 1]) - 2 * ds * (mu * G9 + drag * v[i - 1] ** 2)
            if si[i] < st1: e = max(e, min(v[i - 1] ** 2 + 2 * accel * ds, 9.))
            if inl(lift, uu[i]): e = max(e, vlift ** 2) if e < vlift ** 2 + 6 else e
            for a, b, w in trim:
                if a <= uu[i] <= b and e > w * w: e = max(w * w, v[i - 1] ** 2 - 2 * 6. * ds)
            v[i] = math.sqrt(max(e, vmin ** 2 if si[i] > 3 else .16))
        slow = np.sqrt(.16 + 2 * brake * (S - si)); v = np.minimum(v, slow) if shut or dwell else v
    slowest = float(v[20:-20].min()) if n > 60 else 0; t = np.r_[0, np.cumsum(ds / np.maximum(.25, (v[1:] + v[:-1]) / 2))]
    # banking: the seat is turned towards the force that is felt, as builders do
    hd = np.unwrap(np.arctan2(h[:, 1], h[:, 0])); kap = np.gradient(hd, ds); kap[np.abs(np.degrees(th)) > 50] = 0; roll = np.degrees(np.arctan2(v ** 2 * kap, G9 * np.maximum(.35, np.cos(th)))) * (np.abs(np.sin(th)) < .75); roll = np.clip(gaussian_filter1d(roll, 5, mode="wrap" if shut else "nearest"), -bankmax, bankmax)
    up = np.column_stack([-np.sin(th)[:, None] * h, np.cos(th)]); tg = np.gradient(Q, axis=0) if not shut else (np.roll(Q[:-1], -1, 0) - np.roll(Q[:-1], 1, 0))[np.r_[0:n, 0]]; tg /= np.linalg.norm(tg, axis=1)[:, None]; up -= (up * tg).sum(1)[:, None] * tg; up /= np.linalg.norm(up, axis=1)[:, None]; left = np.cross(up, tg); a = np.radians(roll)[:, None]; up = np.cos(a) * up + np.sin(a) * left
    ground = H(Q[:, 0], Q[:, 1]); low = float((Q[:, 2] - ground).min()); gf = np.linalg.norm(np.gradient(np.gradient(Q, axis=0), axis=0), axis=1) / ds ** 2 * v ** 2 / G9
    # where the track crosses itself: room between
    room = 99.; j = np.arange(0, n, 2)
    for i in j: k = j[(np.abs(j - i) * ds > 12) & (np.abs(j - i) * ds < S - 12)]; m = np.hypot(*(Q[k, :2] - Q[i, :2]).T) < 1.4; room = min(room, float(np.abs(Q[k[m], 2] - Q[i, 2]).min())) if m.any() else room
    print(f"{name:16s} plan {L:4.0f} m, track {S:4.0f} m, {max(Q[:, 2] - ground):4.1f} m high, top {v.max() * 3.6:3.0f} km/h, slowest {slowest * 3.6:3.0f}, {t[-1]:4.0f} s, lowest {low:4.1f} m, room at crossings {room:4.1f} m, bend {gf[4:-4].max():3.1f} g")
    if "-v" in sys.argv and room < 2.2:
        got = []
        for i in j:
            k = j[(j - i) * ds > 12]; k = k[(k - i) * ds < S - 12]; m = np.hypot(*(Q[k, :2] - Q[i, :2]).T) < 1.4; w = [int(a) for a in k[m] if abs(Q[a, 2] - Q[i, 2]) < 2.2]
            for a in w:
                if not got or min(abs(i - g[0]) + abs(a - g[1]) for g in got) > 16: got.append((i, a)); print(f"      {uu[i]:.3f} at {Q[i, 2] - g0:.1f} m and {uu[a]:.3f} at {Q[a, 2] - g0:.1f} m, place {Q[i, :2].round(1)}")
        k = np.argsort(-gf[4:-4])[:3] + 4; print("      hardest bends at", uu[k].round(3), gf[k].round(1))
    if look is None: look = dict()
    b = Q[0]; side = np.array([-tg[0, 1], tg[0, 0]]); bp = b[:2] + side * 2.6 if board is None else np.asarray(board)
    out = dict(name=name, kind=kind, shut=int(shut), ds=round(ds, 5), p=[[round(float(c), 3) for c in (*q, *w)] for q, w in zip(Q, up)], t=[round(float(c), 3) for c in t], g=[round(float(c), 2) for c in ground], cars=cars, gap=gap, trains=trains, dwell=dwell, seats=seats, rows=rows, min=min_cm, board=[round(float(c), 2) for c in (*bp, H(*bp)[0])], tunnel=[[int(a * n), int(b * n)] for a, b in tunnel], **look); return out

inside = lambda p, m=5: r.e0 + m < p[0] < r.e1 - m and r.n0 + m < p[1] < r.n1 - m
Tr, Rd, Gd, hide, style, clr = [], [], [], [], {}, []
PARK = 105806946
if ("way", PARK) in O and inside(geo(PARK).mean(0)):
    area = Polygon(geo(PARK)).buffer(3); mid = lambda i: geo(i)[:-1].mean(0)
    col = lambda rail, spine, leg, car, trim=(235, 235, 230): dict(rail=rail, spine=spine, leg=leg, car=car, trim=trim)
    # ---- coasters. Published: 22 m, 428 m, 72 km/h, a drop of 97 degrees, over-banked curve, loop, block brake, helix; red track, yellow legs
    P = np.vstack([geo(896949532), geo(896949533)[1:]]); q = [k for k in range(len(P)) if not (681942.6 < P[k, 0] < 681945. and 6127578.9 < P[k, 1] < 6127587.5)]; P = P[q]
    Tr.append(track("Vild-Svinet", "coaster", P, (682006.9, 6127532.7), [(0, 1.3), (.045, 1.3), (.2, 1.3), (.262, 8.6), (.318, 1.6), (.385, 1.8), (.455, 9.8), (.495, 9.4), (.535, 6.6), (.60, 3.2), (.67, 3.4), (.735, 2.0), (.80, 3.8), (.865, 1.7), (.93, 1.5), (.975, 1.3)], [(.075, "lift97", dict(top=22., pull=14.)), (.332, "loop", dict(height=13.))], station=(6, 9), lift=[(.05, .098)], vlift=2.0, sense=1, bankmax=105, trim=[(.455, .495, 7.5), (.93, 1, 5.)], cars=1, gap=3.4, trains=2, seats=4, rows=2, min_cm=125, look=col((178, 22, 26), (150, 16, 20), (232, 176, 20), (96, 58, 38)), dwell=16)); hide += [655693211]
    # Published: 16 m, 397 m, 55 km/h, spinning cars. OSM gives four storeys, from the third down to the ground
    P = chain([896949534, 896949535, 896949536, 896949537]); L_ = LineString(P).length
    Tr.append(track("Hankatten", "spin", P, (682025.0, 6127561.5), [(0, 1.0), (.055, 1.0), (.165, 15.6), (.20, 15.8), (.24, 15.4), (.305, 7.4), (.35, 10.6), (.40, 9.2), (.45, 9.8), (.52, 6.8), (.575, 7.8), (.64, 5.4), (.69, 5.9), (.735, 3.2), (.78, 2.4), (.82, 3.3), (.89, 1.2), (1 - .02, 1.0)], station=(5, 7), lift=[(.03, .20)], vlift=2.0, mu=.02, trim=[(.30, .34, 6.), (.55, .58, 6.), (.80, .84, 6.), (.93, 1, 4.)], bankmax=22, cars=1, gap=2, trains=4, seats=2, rows=2, min_cm=110, smooth=1.1, look=col((40, 96, 176), (30, 72, 150), (236, 180, 24), (225, 120, 25)), dwell=9, clear=.7)); hide += [655693210]
    # Published: 14 m, 53 km/h, one train of 20 cars, two tyre lifts, helix, green track and legs
    P = chain([896949550, 896949539, 896949540, 896949538, 896949542, 896949547, 896949548, 896949541, 896949546, 896949545, 896949544, 896949543])
    Tr.append(track("Viktor Vandorm", "coaster", P, (682060., 6127602.7), [(0, 1.0), (.05, 1.0), (.17, 12.6), (.205, 13.6), (.25, 11.6), (.31, 5.0), (.36, 8.2), (.43, .6), (.48, 3.4), (.53, .2), (.56, .2), (.645, 8.8), (.675, 9.0), (.73, 2.0), (.78, 4.6), (.84, -1.2), (.89, 2.2), (.95, .9), (.98, 1.0)], station=(24, 26), lift=[(.03, .215), (.555, .68)], vlift=2.6, trim=[(.93, 1, 5.)], cars=20, gap=1.55, trains=1, seats=2, rows=1, min_cm=90, bankmax=48, look=col((52, 128, 48), (36, 98, 38), (62, 140, 58), (96, 160, 44)), dwell=16, clear=1.0)); hide += [677217368]
    # Published: 4.5 m, 128 m, 30 km/h
    Tr.append(track("Hundeprutten", "coaster", chain([896949552, 896949553, 896949551]), (681987., 6127452.6), [(0, .8), (.06, .8), (.23, 4.4), (.28, 4.4), (.40, 1.9), (.505, 3.6), (.55, 3.5), (.66, 1.5), (.72, 1.9), (.785, 1.0), (.88, .8), (.97, .8)], station=(8, 9), lift=[(.04, .285)], vlift=1.6, trim=[(.92, 1, 3.)], cars=8, gap=1.5, trains=1, seats=2, rows=1, min_cm=95, bankmax=30, look=col((236, 176, 28), (206, 44, 36), (48, 110, 190), (178, 122, 66)), dwell=12, clear=.7)); hide += [196364025]
    # Log flume: published 220 m and two drops
    Tr.append(track("Vandrotten", "flume", chain([897023404, 897023405, 897023406]), (682050.5, 6127472.), [(0, 1.0), (.05, 1.0), (.215, 4.2), (.29, 4.6), (.31, 4.5), (.375, 1.5), (.43, 1.4), (.532, 6.6), (.60, 9.4), (.62, 9.4), (.70, 9.2), (.80, 9.1), (.862, 9.0), (.945, 1.0), (.97, 1.0)], station=(4, 5), lift=[(.05, .295), (.43, .61)], vlift=1.7, mu=.03, trim=[(0, .29, 1.8), (.385, .43, 3.), (.61, .862, 2.6), (.945, 1, 4.)], cars=1, gap=3, trains=4, seats=1, rows=4, min_cm=100, bankmax=0, smooth=2.0, look=col((92, 128, 150), (120, 82, 50), (120, 82, 50), (122, 78, 42)), dwell=9, clear=.8, accel=.6)); hide += [196358731, 655693208]
    # ---- river rafting on the mapped canal: water only runs down, a belt lifts the rafts behind the station
    P = geo(196352636); i = int(np.argmin(np.hypot(*(P - geo(292906182)[-1]).T))); P = np.vstack([P[i:], geo(225879523)[1:], geo(225879524)[1:], geo(292906180)[1:], geo(292906182)[1:]]); stn = (682128., 6127577.)
    L_, X_, D_ = plan(P, stn, 2.5); u_ = np.arange(0, 1, .004); q = X_(u_ * L_); gz = H(*q.T) + .45; cul = Polygon(geo(292906180)[[0, 1, 2]]).buffer(3.5) if len(geo(292906180)) > 2 else LineString(geo(292906180)).buffer(3.5); inn = np.array([cul.contains(Point(p)) for p in q]); gz[inn] = 0; a_ = np.maximum.accumulate(gz[::-1])[::-1]; g0 = float(H(*stn)[0]); low = min(a_[-1], a_[u_ > .97].max()); a_ = np.where(u_ < .05, low, np.where(u_ < .11, low + (max(a_[u_ > .11].max(), low + 3.) - low) * (u_ - .05) / .06, a_)); a_[u_ > .97] = low; a_ = np.r_[a_[:28], np.minimum.accumulate(a_[28:])]
    d0 = float(H(*X_(0.))[0]); tun = u_[inn]; Tr.append(track("B\u00e6ver Rafting", "raft", P, stn, [(float(a), float(b - d0)) for a, b in zip(u_[::4], a_[::4])], smooth=2.5, const=3.6, cars=1, gap=3, trains=9, seats=6, rows=1, min_cm=100, bankmax=0, look=col((150, 146, 138), (128, 122, 112), (128, 122, 112), (196, 60, 40)), dwell=10, clear=None, tunnel=[(float(tun.min()), float(tun.max()))])); hide += [677215518]
    # ---- slow rides
    Tr.append(track("Hestep\u00e6rerne", "horse", geo(896949554), (681914.5, 6127487.5), [(0, .35), (.5, .35)], smooth=.9, const=1.9, cars=1, gap=2, trains=7, seats=1, rows=1, bankmax=0, look=col((150, 110, 70), (120, 84, 52), (120, 84, 52), (146, 98, 60)), dwell=8, clear=.32)); hide += [677215325]
    P = np.array(max(getattr(linemerge([LineString(geo(e["id"])) for (k, i), e in O.items() if k == "way" and (e.get("tags") or {}).get("railway") == "narrow_gauge" and i != 1177879492 and area.contains(Point(geo(i)[0]))]), "geoms", None) or [linemerge([LineString(geo(e["id"])) for (k, i), e in O.items() if k == "way" and (e.get("tags") or {}).get("railway") == "narrow_gauge" and i != 1177879492 and area.contains(Point(geo(i)[0]))])], key=lambda q: q.length).coords)
    Tr.append(track("M\u00e5geklatterne", "mono", P, (681893., 6127463.), [(0, 2.6), (.5, 2.9)], smooth=1.4, const=2.0, cars=1, gap=2, trains=6, seats=2, rows=1, bankmax=0, look=col((240, 240, 236), (206, 44, 36), (232, 176, 28), (235, 235, 232)), dwell=8, clear=2.6))
    ring_ = [m for m in O["relation", 2639096]["members"] if m.get("geometry")]; pl = lambda m: Polygon([T.transform(p["lon"], p["lat"]) for p in m["geometry"]]); out_ = max((pl(m) for m in ring_ if m["role"] == "outer"), key=lambda q: q.area); inn_ = max((pl(m) for m in ring_ if m["role"] == "inner"), key=lambda q: q.area)
    P = []
    for a in np.arange(0, 1, .01):   # half-way between the island and the bank
        p = inn_.exterior.interpolate(a, normalized=True); q = out_.exterior.interpolate(out_.exterior.project(p)); P.append(((p.x + q.x) / 2, (p.y + q.y) / 2))
    lvl = np.load(r.cache / "lvl.npy"); wl = lambda x, y: float(lvl[int((y - r.n0) / 2), int((x - r.e0) / 2)]); w_ = [wl(*p) for p in P]; w_ = float(np.nanmedian([w for w in w_ if w > -50])); print("water in the ring", w_)
    P = np.array(P); d0 = float(H(*P[int(np.argmin(np.hypot(*(P - [681902., 6127464.]).T)))])[0]); Tr.append(track("S\u00f8l\u00f8ven", "boat", P, (681902., 6127464.), [(0, w_ - d0), (.5, w_ - d0)], smooth=3, const=1.6, cars=1, gap=3, trains=8, seats=2, rows=2, bankmax=0, look=col((0, 0, 0), (0, 0, 0), (0, 0, 0), (70, 96, 120)), dwell=8, clear=None, datum=d0)); hide += [677217398]
    Tr.append(track("Leo-Farterne", "kart", geo(897028299), (681838., 6127372.6), [(0, .05), (.5, .05)], smooth=1.2, const=2.6, cars=1, gap=2, trains=7, seats=2, rows=1, bankmax=0, look=col((70, 70, 72), (0, 0, 0), (0, 0, 0), (196, 40, 36)), dwell=8, clear=.05)); hide += [655693188]
    # ---- rides that stay in one place: name, kind, place, heading (degrees from east), size
    def ride(name, kind, p, yaw=0, **k): z = float(H(*p)[0]); Rd.append(dict(name=name, kind=kind, x=round(float(p[0]), 2), y=round(float(p[1]), 2), z=round(z, 2), yaw=round(float(yaw), 1), **k)); print(f"{name:16s} {kind} at {p[0]:.0f},{p[1]:.0f}")
    # pendulum: 117 km/h at the seats is the swing (arm 21 m, 130 degrees) plus the turning ring (4.5 m, 1.45 rad/s); the motion is integrated with a motor that pushes along
    def swing(arm, goal, push, hold, dt=.05, damp=.004, stop=.35):
        a, w, t, A, best, held = 0., .02, 0., [0.], 0., 0.; goal = math.radians(goal)
        while t < 400:
            E = w * w / 2 + G9 / arm * (1 - math.cos(a)); Eg = G9 / arm * (1 - math.cos(goal)); full = E > Eg * .985; held += dt if full or held else 0
            m = push * np.sign(w) * min(1, max(0, (Eg - E) / (Eg * .02) + .0)) if held < hold else -stop * push * np.sign(w) * 1.6
            for _ in range(10): w += (-G9 / arm * math.sin(a) - damp * w + m) * dt / 10; a += w * dt / 10
            t += dt; A.append(a)
            if held >= hold and E < .0012 * G9 / arm + .002: break
        A = np.array(A); k = int(1.5 / dt); A[-k:] *= np.linspace(1, 0, k); w_ = np.abs(np.gradient(A, dt)).max(); print(f"   swing {len(A) * dt:.0f} s, {np.degrees(np.abs(A).max()):.0f} degrees, {w_ * arm * 3.6:.0f} km/h without the ring"); return [round(float(np.degrees(q)), 2) for q in A[::2]]
    ride("Svend Svingarm", "pendulum", node(8337359870), 35, arm=21., pivot=25., r=4.5, spin=83., seats=30, min=140, dwell=14, a=swing(21., 130, .062, 22)); clr.append([*node(8337359870), 24])
    ride("Cobrat\u00e5rnet", "tower", mid(677216235), 0, top=40., r=2.1, seats=12, min=120, dwell=12); hide += [677216235]; clr.append([*mid(677216235), 7])
    ride("Klaptorsken", "ship", node(8337377638) + [-1.5, 3.5], 100, arm=9.5, pivot=11.5, seats=32, min=110, dwell=12, a=swing(9.5, 62, .075, 18)); clr.append([*node(8337377638), 11])
    q = geo(1177879492); c = q.mean(0); d = q[-1] - q[0]; ride("Albatossen", "disko", c, math.degrees(math.atan2(d[1], d[0])), arm=12., pivot=13.1, seats=24, min=120, dwell=12, a=swing(12., 68, .07, 20)); clr.append([*c, 14])
    ride("Skildpadden", "chairs", mid(677215232), 0, r=5., high=7.2, seats=16, min=100, dwell=12, run=60); hide += [677215232]; clr.append([*mid(677215232), 9])
    ride("Ormen", "worm", mid(677216843), 0, r=3.7, seats=16, min=0, dwell=10, run=45); hide += [677216843]; clr.append([*mid(677216843), 6])
    ride("Dragen", "worm", node(8337377672), 0, r=4.2, seats=16, min=90, dwell=10, run=45); clr.append([*node(8337377672), 6.5])
    ride("Sprutten", "squid", node(8337377639) + [3, 3], 0, r=5.2, seats=16, min=90, dwell=10, run=50); clr.append([*node(8337377639), 9])
    for k, o in enumerate(((-5, 0), (3, 4.5), (4, -4))): ride("Kragetr\u00e6erne".replace("\u00e6e", "\u00e6e") if k == 0 else "", "crow", node(8337377635) + o, 120 * k, top=8. + k, seats=6, min=100, dwell=9); clr.append([*(node(8337377635) + o), 4.5])
    Rd[-3]["name"] = "Kragetr\u00e6erne"; q = np.array([(geo(i)[0], geo(i)[-1]) for i in (960059987, 960059988, 960059989, 960059990)]); q = np.array([a if a[0][1] < a[1][1] else a[::-1] for a in q]); clr += [[*(a[0] + (a[1] - a[0]) * f), 6] for a in q[:1] for f in np.linspace(0, 1, 9)]
    ride("Rejen", "slide", q[:, 0].mean(0), math.degrees(math.atan2(*(q[:, 1] - q[:, 0]).mean(0)[::-1])), len=round(float(np.hypot(*(q[0][1] - q[0][0]))), 1), lanes=4, top=5.4, seats=1, min=90, dwell=6, water=round(float(np.nanmax([wl(*(q[0][0] + (q[0][1] - q[0][0]) * f)) for f in (.5, .7, .85)])), 2))
    ride("Pelle Piratspr\u00f8jt", "pirate", node(8337377636), 20, top=9.); clr.append([*node(8337377636), 10]); ride("Bisonfortet", "fort", node(8337377674) + [0, 0], 0)
    # ---- the gate: north of the hall, across the mapped gate; look after the general form of the real one, letters and figures are not copied
    ride("", "gate", node(2346905810) + [3.5, 0], 90, w=25.); clr.append([*(node(2346905810) + [3.5, 0]), 9])
    # sweets as big as trees: own idea, at the squares between the paths
    for k, p in enumerate([(681805, 6127470), (681850, 6127405), (681890, 6127440), (681943, 6127520), (682000, 6127602), (682072, 6127560), (682120, 6127480), (681960, 6127442), (682030, 6127430)]): ride("", "sweet", p, k * 40, k=k)
    tables = [[round(float(c), 2) for c in (*p, H(*p)[0])] + [round(math.degrees(math.atan2(p[1] * 7 % 3 - 1.5, p[0] * 5 % 3 - 1.5)), 1)] for p in (node(i) for (k, i), e in O.items() if k == "node" and (e.get("tags") or {}).get("leisure") == "picnic_table") if area.contains(Point(p))]
    # stalls: a sign and an awning on the side towards the nearest path
    foot = [LineString(geo(i)) for (k, i), e in O.items() if k == "way" and (e.get("tags") or {}).get("highway") == "footway" and e.get("geometry") and area.contains(Point(geo(i)[0]))]; stalls = []; seen = set()
    blds = [(i, e["tags"], Polygon(geo(i))) for (k, i), e in O.items() if k == "way" and "building" in (e.get("tags") or {}) and len(e.get("geometry") or []) > 3 and area.intersects(Polygon(geo(i)))]
    food = [(e["tags"]["name"], node(i)) for (k, i), e in O.items() if k == "node" and (e.get("tags") or {}).get("amenity") in ("ice_cream", "fast_food", "cafe", "cinema") and e["tags"].get("name")] + [(t["name"], np.array(b.centroid.coords[0])) for i, t, b in blds if t.get("amenity") and t.get("name")]
    for nm, p in food:
        if not area.contains(Point(p)): continue
        nm = nm.replace("BonBon-Land ", "").replace("Bon Bon Land ", "").replace("Comboy", "Cowboy"); i, t, b = min(((i, t, b) for i, t, b in blds if i not in hide), key=lambda q: q[2].distance(Point(p)))
        if nm in seen or b.distance(Point(p)) > 15 or not b.is_valid: continue
        seen.add(nm); q = np.array(b.exterior.coords); sg = 1 if b.exterior.is_ccw else -1; best = None
        for u, v in zip(q, q[1:]):
            l = math.dist(u, v)
            if l < 2.6: continue
            m = (u + v) / 2; n = np.array([v[1] - u[1], u[0] - v[0]]) * sg / l; f = min(w.distance(Point(m + n * 1.5)) for w in foot); cost = f + .7 * math.dist(m, p)
            if any(math.dist(m, s[1:3]) < 5 for s in stalls): continue
            if best is None or cost < best[0]: best = (cost, m, n, l)
        if best: _, m, n, l = best; stalls.append([nm, round(float(m[0]), 2), round(float(m[1]), 2), round(float(H(*(m + n))[0]), 2), round(math.degrees(math.atan2(n[1], n[0])), 1), round(min(l * .8, 6.5), 2)])
    print("stalls", [s[0] for s in stalls], "tables", len(tables))
    WALL = ["plaster_yellow", "wood", "brick_red", "plaster_white", "wood"]
    for i, t, b in blds:
        if b.area < 5000 and i not in hide: style[i] = [WALL[i % 5], "tile_red" if b.area < 700 else "eternit", None]
    # trees that stand in the way of a track
    for t in Tr:
        w = {"coaster": 3.6, "spin": 3.4, "flume": 3., "raft": 3.4, "horse": 2., "mono": 2., "boat": 2., "kart": 2.}[t["kind"]]; clr += [[p[0], p[1], w] for p in t["p"][::4]]
    q = np.array(geo(12457333) if ("way", 12457333) in O else [(0, 0)]); pr = Polygon(geo(918282207)); ducks = []
    pond = [m for m in O["relation", 12457333]["members"] if m.get("geometry") and m["role"] == "outer"]; pond = Polygon(np.vstack([np.array([T.transform(p["lon"], p["lat"]) for p in m["geometry"]]) for m in pond[:1]])).buffer(0)
    for k in range(5):
        for a in np.arange(0, 1, .01):
            p = pr.buffer(1.7).exterior.interpolate((a + k * .17) % 1, normalized=True)
            if pond.contains(p.buffer(2.2)) and all(math.dist((p.x, p.y), z[:2]) > 3.4 for z in ducks): ducks.append([round(p.x, 2), round(p.y, 2), round(wl(p.x, p.y), 2), k * 70]); break
    print("duck boats", len(ducks), ducks[:1])
else: tables, stalls, ducks = [], [], []
# ---------------------------------------------------------------- garden centres: mapped glasshouses get pitched glass roofs, plants stand between the house and its car park
for (k, i), e in list(O.items()):
    t = e.get("tags") or {}
    if t.get("shop") != "garden_centre" or k != "node" or not inside(node(i)): continue
    p = Point(node(i)); b = min((Polygon(geo(j)) for (a, j), f in O.items() if a == "way" and (f.get("tags") or {}).get("building") == "greenhouse" and f.get("geometry") and np.hypot(*(geo(j)[0] - [p.x, p.y])) < 250), key=lambda q: q.distance(p), default=None)
    if b is None or b.distance(p) > 40: continue
    bi = next(j for (a, j), f in O.items() if a == "way" and (f.get("tags") or {}).get("building") == "greenhouse" and f.get("geometry") and Polygon(geo(j)).equals(b)); q = np.array(b.exterior.coords); e_ = np.diff(q, axis=0); l = np.hypot(*e_.T); m = int(np.argmax(l)); yaw = math.atan2(e_[m, 1], e_[m, 0]); c = b.centroid; loc = rotate(b, -math.degrees(yaw), origin=c); x0, y0, x1, y1 = loc.bounds; spans = []; n = max(1, round((y1 - y0) / 6.4)); w = (y1 - y0) / n
    for j in range(n):
        s = loc.intersection(box(x0 - 1, y0 + j * w + w * .35, x1 + 1, y0 + j * w + w * .65))
        for g in getattr(s, "geoms", [s]):
            if g.is_empty or g.area < 6: continue
            u0, _, u1, _ = g.bounds; cy = y0 + (j + .5) * w; ca, sa = math.cos(yaw), math.sin(yaw); W_ = lambda u, v: (c.x + (u - c.x) * ca - (v - c.y) * sa, c.y + (u - c.x) * sa + (v - c.y) * ca); spans.append([round(z, 2) for z in (*W_(u0, cy), *W_(u1, cy), w)])
    cp = min((Polygon(geo(j)) for (a, j), f in O.items() if a == "way" and (f.get("tags") or {}).get("amenity") == "parking" and len(f.get("geometry") or []) > 3 and np.hypot(*(geo(j)[0] - [p.x, p.y])) < 250), key=lambda q: q.distance(b) + abs(q.area - 4000) / 500)
    pc = np.array(cp.centroid.coords[0]); best = None
    for u, v in zip(q, q[1:]):   # the front: a long wall that looks at the car park
        d = math.dist(u, v)
        if d < 9: continue
        mm = (u + v) / 2; nn = np.array([v[1] - u[1], u[0] - v[0]]) / d * (1 if b.exterior.is_ccw else -1); g = cp.distance(Point(mm + nn * 3)) - .15 * d + (0 if (pc - mm) @ nn > 0 else 60)
        if best is None or g < best[0]: best = (g, mm, nn, d)
    _, mm, nn, d = best; zb = float(H(*b.centroid.coords[0])[0]); pl = []; yard = b.convex_hull.difference(b.buffer(1.6)).difference(cp.buffer(.5)); yard = max(getattr(yard, "geoms", [yard]), key=lambda q: q.area - 4 * q.distance(cp)).buffer(-1.2); yl = rotate(yard, -math.degrees(yaw), origin=c); a0, b0, a1, b1 = yl.bounds; ca, sa = math.cos(yaw), math.sin(yaw)
    for u in np.arange(a0 + 1.5, a1 - 1.4, 3.6):
        for v in np.arange(b0 + .8, b1 - .7, 2.9):
            if yl.contains(box(u - 1.2, v - .6, u + 1.2, v + .6)): z = (c.x + (u - c.x) * ca - (v - c.y) * sa, c.y + (u - c.x) * sa + (v - c.y) * ca); pl.append([round(z[0], 2), round(z[1], 2), round(float(H(*z)[0]), 2), round(math.degrees(yaw), 1)])
    Gd.append(dict(name=t["name"].split(" N\u00e6")[0], id=bi, eave=3.6, spans=spans, front=[round(float(mm[0]), 2), round(float(mm[1]), 2), round(float(H(*(mm + nn))[0]), 2), round(math.degrees(math.atan2(nn[1], nn[0])), 1), round(d, 1)], tables=pl)); style[bi] = ["glass", "glass", 3.6]; print("garden centre", t["name"], len(spans), "roofs", len(pl), "tables, front", Gd[-1]["front"])
hide += [196359202, 677215136, 677216150]  # where a platform of ours stands, and sheds the trains would hit
style[196364043] = ["wood", "tile_red", 5.3]; open_ = [677215470, 196364043, 655693212]  # houses the ride goes through: only their roofs, on posts
sh = [q[2:4] for q in json.loads(gzip.decompress((WORLD / "regions" / r.name / "sites.json.gz").read_bytes()))["shops"]]; n_ = len(stalls); stalls = [s for s in stalls if all(math.dist(s[1:3], q) > s[5] / 2 + 2 for q in sh)]; print("stalls", len(stalls), "of", n_)  # not in front of a door
out = dict(noshop=["B\u00e6vershop"], open=open_, tracks=Tr, rides=Rd, gardens=Gd, tables=tables, stalls=stalls, ducks=ducks, hide=hide, style={str(k): v for k, v in style.items()}, clear=[[round(float(v), 1) for v in c] for c in clr]); p = WORLD / "regions" / r.name / "park.json.gz"; p.write_bytes(gzip.compress(json.dumps(out, ensure_ascii=False).encode(), 6)); print(p.stat().st_size // 1024, "KB")
