"""Region rasters (2 m): LiDAR terrain, water surface, road-conditioned heights, ground classes."""
import math
import numpy as np
import shapely
import shapely.ops
from PIL import Image, ImageDraw
from scipy import ndimage as ndi, spatial
from concurrent.futures import ThreadPoolExecutor
from .region import TO_LL
from .fetch import dem_file
from .features import polys

RES = 2.0; PAD = 20  # cells of margin around the region
GRASS, LAWN, FARMLAND, FOREST, YARD, PAVED, GRAVEL, SAND, DIRT, WETLAND, MEADOW, WATERBED, SCRUB, FARMYARD, PITCH = range(15)
CROP0 = 32  # 32..39 = crop variants


class Grid:
    def __init__(self, region):
        self.dem_z = region.dem_z
        self.x0, self.y0 = region.e0 - PAD * RES, region.n0 - PAD * RES
        self.w = int((region.e1 - region.e0) / RES) + 1 + 2 * PAD; self.h = int((region.n1 - region.n0) / RES) + 1 + 2 * PAD

    def px(self, x, y): return (np.asarray(x) - self.x0) / RES, (np.asarray(y) - self.y0) / RES

    def sample(self, a, x, y):
        cx, cy = self.px(x, y); return ndi.map_coordinates(a, [np.atleast_1d(cy), np.atleast_1d(cx)], order=1, mode="nearest")

    def mask(self, geoms):
        im = Image.new("L", (self.w, self.h), 0); self.draw(im, geoms, 1); return np.asarray(im).astype(bool)

    def draw(self, im, geoms, v):
        d = ImageDraw.Draw(im)
        for g in geoms:
            for p in polys(g):
                pts = lambda r: [((x - self.x0) / RES, (y - self.y0) / RES) for x, y, *_ in r.coords]
                if not p.interiors: d.polygon(pts(p.exterior), fill=v); continue
                x0, y0, x1, y1 = p.bounds
                bx = [max(0, int((x0 - self.x0) / RES) - 1), max(0, int((y0 - self.y0) / RES) - 1), min(self.w, int((x1 - self.x0) / RES) + 2), min(self.h, int((y1 - self.y0) / RES) + 2)]
                if bx[2] <= bx[0] or bx[3] <= bx[1]: continue
                m = Image.new("1", (bx[2] - bx[0], bx[3] - bx[1]), 0); md = ImageDraw.Draw(m)
                sh = lambda r: [(a - bx[0], b - bx[1]) for a, b in pts(r)]
                md.polygon(sh(p.exterior), fill=1)
                for i in p.interiors: md.polygon(sh(i), fill=0)
                im.paste(v, tuple(bx), m)


def _part(a, k, x, y):
    """The piece of a tile k levels coarser that covers tile x, y, at full size."""
    if not k: return a
    n = 512 >> k; o = (np.arange(512) + .5) / 2 ** k - .5; jj, ii = np.meshgrid(o + (y % 2 ** k) * n, o + (x % 2 ** k) * n, indexing="ij"); return ndi.map_coordinates(a, [jj, ii], order=1, mode="nearest")


def terrain(grid):
    """Resample DHM/Terraen from Web-Mercator terrarium tiles to the UTM grid."""
    DEM_Z = grid.dem_z
    step = 50; gx = np.arange(0, grid.w + step, step); gy = np.arange(0, grid.h + step, step)
    X, Y = np.meshgrid(grid.x0 + gx * RES, grid.y0 + gy * RES)
    lon, lat = TO_LL.transform(X, Y); n = 2 ** DEM_Z * 512
    U = (lon + 180) / 360 * n; V = (1 - np.arcsinh(np.tan(np.radians(lat))) / math.pi) / 2 * n
    out = np.zeros((grid.h, grid.w), np.float32); B = 500

    def block(j, i):
        jj, ii = np.mgrid[j:min(j + B, grid.h), i:min(i + B, grid.w)].astype(float)
        u, v = (ndi.map_coordinates(a, [jj / step, ii / step], order=1) for a in (U, V))
        tx0, ty0, tx1, ty1 = int((u.min() - 4) // 512), int((v.min() - 4) // 512), int((u.max() + 4) // 512), int((v.max() + 4) // 512)
        m = np.zeros(((ty1 - ty0 + 1) * 512, (tx1 - tx0 + 1) * 512), np.float32)
        for ty in range(ty0, ty1 + 1):
            for tx in range(tx0, tx1 + 1):
                p, k = dem_file(DEM_Z, tx, ty)
                if p:
                    a = np.asarray(Image.open(p).convert("RGB")).astype(np.float32)
                    m[(ty - ty0) * 512:(ty - ty0 + 1) * 512, (tx - tx0) * 512:(tx - tx0 + 1) * 512] = _part(a[..., 0] * 256 + a[..., 1] + a[..., 2] / 256 - 32768, k, tx, ty)
        m = ndi.gaussian_filter(m, 1.0)  # ~0.7 m: anti-alias to the 2 m grid
        out[j:j + B, i:i + B] = ndi.map_coordinates(m, [v - ty0 * 512 - .5, u - tx0 * 512 - .5], order=1, mode="nearest")
    with ThreadPoolExecutor(4) as ex:
        list(ex.map(lambda a: block(*a), [(j, i) for j in range(0, grid.h, B) for i in range(0, grid.w, B)]))
    return out


def dig(grid, hgt, tubes):
    """Ground over road tunnels is brought up to cover the tube, and a hole left where it would stand across the mouth.
    tubes: [(line, width, [(metres, floor)], (mouth at the start, at the end))]. Returns the ground and the holes."""
    out = hgt.copy(); hole = np.zeros(hgt.shape, bool)
    for line, w, hz, ends in tubes:
        ks, kz = np.array(hz).T; L = line.length
        for a in np.arange(0, L, 400):
            seg = shapely.ops.substring(line, a, min(L, a + 400)); x0, y0, x1, y1 = seg.buffer(w / 2 + 9).bounds; (cx0, cx1), (cy0, cy1) = [np.sort(v) for v in grid.px(np.array([x0, x1]), np.array([y0, y1]))]
            i0, i1, j0, j1 = max(0, int(cy0)), min(grid.h, int(cy1) + 2), max(0, int(cx0)), min(grid.w, int(cx1) + 2)
            if i1 <= i0 or j1 <= j0: continue
            X, Y = np.meshgrid(grid.x0 + np.arange(j0, j1) * RES, grid.y0 + np.arange(i0, i1) * RES); P = shapely.points(X, Y); d = shapely.distance(P, seg); s = shapely.line_locate_point(line, P); z = np.interp(s, ks, kz)
            lid = (d < w / 2 + 2.6) & ((s > 5) | (not ends[0])) & ((s < L - 5) | (not ends[1])); v = out[i0:i1, j0:j1]; out[i0:i1, j0:j1] = np.where(lid, np.maximum(v, z + 6.3), v)
            hole[i0:i1, j0:j1] |= (d < w / 2 + 1.2) & ((s < 7) & ends[0] | (s > L - 7) & ends[1]) & (s > .5) & (s < L - .5)
    for line, w, _, ends in tubes:   # nothing is piled up in front of a mouth, by the tube beside it either
        q = np.asarray(line.coords)[:, :2]
        for m, o, n in ((ends[0], q[0], q[1]), (ends[1], q[-1], q[-2])):
            u = (o - n) / max(.1, math.dist(o, n)); m and (lambda f: out.__setitem__(f, np.minimum(out, hgt)[f]))(grid.mask([shapely.LineString([o + u * 40, o - u * 4]).buffer(w / 2 + 1.6, cap_style="flat")]))
    lane = getattr(grid, "lane", None); grid.free = []
    if lane is not None: out = np.where(lane, np.minimum(out, hgt), out)
    for line, w, hz, ends in tubes:   # where an open way down lies against a tube, the tube stands free: ground that falls from its lid to the lane would pass right through it
        b = line.buffer(w / 2 + 2.6, cap_style="flat"); x0, y0, x1, y1 = b.bounds; (cx0, cx1), (cy0, cy1) = [np.sort(v) for v in grid.px(np.array([x0, x1]), np.array([y0, y1]))]; i0, i1, j0, j1 = max(0, int(cy0)), min(grid.h, int(cy1) + 2), max(0, int(cx0)), min(grid.w, int(cx1) + 2); L = line.length
        if i1 <= i0 or j1 <= j0: continue
        v = out[i0:i1, j0:j1]; I, J = np.nonzero(grid.mask([b])[i0:i1, j0:j1])
        if not len(I): continue
        P = shapely.points(grid.x0 + (J + j0) * RES, grid.y0 + (I + i0) * RES); s = shapely.line_locate_point(line, P); d = shapely.distance(P, line); z = np.interp(s, *np.array(hz).T); g = v[I, J]; far = ((s > 9) | (not ends[0])) & ((s < L - 9) | (not ends[1])); n = (s // 2).astype(int)
        free = np.zeros(int(L // 2) + 3, bool); free[n[far & (g < z + 5) & (d < w / 2 + .7)]] = True
        if not free.any(): continue
        free = ndi.binary_dilation(ndi.binary_closing(np.pad(free, 4), iterations=3)[4:-4]); k = far & free[n] & ((g > z + 5) | (d < w / 2 + .7)); v[I[k], J[k]] = np.minimum(g[k], z[k] - .12)
        t = np.flatnonzero(np.diff(np.concatenate([[0], free.astype(int), [0]])))   # the stretches: where they begin and end, in pieces of 2 m
        for a, b in zip(t[::2] * 2., t[1::2] * 2.):   # no ground where it climbs back onto the lid, across the tube, and no paving on it either
            for e in (a, b):
                if 4 < e < L - 4: q = far & (np.abs(s - e) < 3.2) & (d < w / 2 + .7); hole[i0:i1, j0:j1][I[q], J[q]] = True
            grid.free.append(shapely.ops.substring(line, max(0, a - 5), min(L, b + 5)).buffer(w / 2 + 1.2, cap_style="flat"))
    return out, hole


def under_high(grid, dtm, decks, reach=70, room=5):
    """The elevation model keeps parts of long bridges as a ridge, on land and in the sea. Takes away what is narrower than
    100 m within reach of a deck, where that is well above the ground. decks: [(line, [(distance, height)])]. The bank a road
    climbs to its bridge is such a ridge too: past the ends all stays, and towards them the ground may rise to the deck."""
    out = dtm.copy(); q = 4; E = [shapely.Point(l.coords[i]) for l, _ in decks for i in (0, -1)]
    for line, hz in decks:
        ks, kz = np.array(hz).T; L = line.length; free = [(shapely.Point(line.coords[i]), at, float(kz[i])) for i, at in ((0, 0.), (-1, L)) if sum(o.distance(shapely.Point(line.coords[i])) < 1 for o in E) < 2]   # ends where no other deck goes on
        for a in np.arange(0, L, 600):   # in pieces: a long bridge crosses the whole grid
            seg = shapely.ops.substring(line, a, min(L, a + 600)); x0, y0, x1, y1 = seg.buffer(reach + 160).bounds; (cx0, cx1), (cy0, cy1) = [np.sort(v) for v in grid.px(np.array([x0, x1]), np.array([y0, y1]))]
            i0, i1, j0, j1 = max(0, int(cy0)), min(grid.h, int(cy1)), max(0, int(cx0)), min(grid.w, int(cx1))
            if i1 - i0 < 40 or j1 - j0 < 40: continue
            w = out[i0:i1, j0:j1]; n = int(100 / (RES * q)) | 1; low = ndi.grey_opening(ndi.minimum_filter(w, q)[::q, ::q], (n, n), mode="nearest"); low = ndi.zoom(low, q, order=1, mode="nearest", grid_mode=True); low = np.pad(low, ((0, max(0, w.shape[0] - low.shape[0])), (0, max(0, w.shape[1] - low.shape[1]))), mode="edge")[:w.shape[0], :w.shape[1]]
            X, Y = np.meshgrid(grid.x0 + np.arange(j0, j1) * RES, grid.y0 + np.arange(i0, i1) * RES); P = shapely.points(X, Y); shapely.prepare(seg); near = shapely.dwithin(P, seg, reach); z = np.zeros(w.shape, np.float32); z[near] = np.interp(a + shapely.line_locate_point(seg, P[near]), ks, kz); k = near & (z > low + room)
            for e, at, ze in free:
                if seg.distance(e) > 250: continue   # the end may lie in the next piece
                s_ = shapely.line_locate_point(line, P[near]); bank = np.where(np.abs(s_ - at) < .5, 1e9, ze + 1 - .45 * np.maximum(0, shapely.distance(P[near], e) - 14)); low[near] = np.maximum(low[near], np.minimum(w[near], bank))
            out[i0:i1, j0:j1] = np.where(k, np.minimum(w, low), w)
    return out


def water(dtm, mask):
    """Water level = heavily smoothed LiDAR water return; bed is carved below it."""
    f = mask.astype(np.float32); s = 10
    wsum = ndi.gaussian_filter(f, s)
    lvl = np.where(wsum > 1e-3, ndi.gaussian_filter(np.where(mask, dtm, 0), s) / np.maximum(wsum, 1e-3), dtm).astype(np.float32)
    d = ndi.distance_transform_edt(mask) * RES; depth = np.minimum(d * .35, 2.5) + np.clip((d - 2.5 / .35) * .2, 0, 3.5)  # up to 6 m, to have something to dive in
    return lvl, np.where(mask, np.minimum(dtm, lvl) - depth, dtm).astype(np.float32)


def mend(d, z):
    """The height of a road that leads to a bridge, d metres from the end of the bridge. The ground falls away into the gap a few
    metres before the end the map gives, and road and deck would sink with it: from there the grade of the road behind is kept."""
    step = np.gradient(z, d) if len(d) > 3 else np.zeros(len(d)); steep = np.nonzero((step > .12) & (d < 35))[0]
    if not len(steep): return z
    d0 = d[steep[-1]] + 3; k = (d >= d0) & (d <= d0 + 25)
    if k.sum() < 4 or np.ptp(d[k]) < 8: return z
    m, c = np.polyfit(d[k], z[k], 1); mid = d[k].mean(); m, c = (g := float(np.clip(m, -.06, .06))), m * mid + c - g * mid; line = m * d + c
    return np.where(d < d0, np.maximum(z, line), z) if line[0] - z[0] > .4 else z


def approaches(lines, Z, gaps, sign=1):
    """sign -1: towards the mouths of tunnels, where the ground rises to the lid instead. Mends the profiles Z (one height for each point of each line, about 1 m apart) towards the ends of bridges, over several ways if they are short."""
    key = lambda c: (round(c[0], 1), round(c[1], 1)); at = {}; n = 0
    for i, c in enumerate(lines):
        for e in (0, -1): at.setdefault(key(c[e]), []).append((i, e))
    for g in gaps:
        for i, e in at.get(g, []):
            ch, used, D, far = [], {i}, [], 0.
            while True:
                o = np.arange(len(lines[i])) if e == 0 else np.arange(len(lines[i]))[::-1]; c = lines[i][o]; ch += [(i, k) for k in o]; D.append(far + np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))])); far = D[-1][-1]; end = key(c[-1])
                if far > 64 or end in gaps: break
                q = c[-1] - c[max(0, len(c) - 6)]; q = q / max(np.hypot(*q), .01); nx = []
                for j, f in at.get(end, []):
                    if j in used: continue
                    b = lines[j] if f == 0 else lines[j][::-1]; r = b[min(5, len(b) - 1)] - b[0]; nx.append((float(q @ r) / max(np.hypot(*r), .01), j, f))
                if not nx or max(nx)[0] < .8: break
                _, i, e = max(nx); used.add(i)
            D = np.concatenate(D); z = sign * np.array([Z[a][b] for a, b in ch]); k = np.concatenate([[True], np.diff(D) > .01]); y = mend(D[k], z[k])
            if y is not z[k] and np.any(y > z[k] + .05):
                n += 1; y = np.interp(D, D[k], y)
                for (a, b), v in zip(ch, y): Z[a][b] = sign * max(sign * Z[a][b], v)
    return n


def below(lines, S, Z, verts, decks, stop, reach=110, fall=.05, most=6.):
    """Roads under bridges. A coarse elevation model mixes the bank of the bridge with the road below it, which then climbs the bank on
    both sides and drops into the opening. Within reach of the bridge the road keeps to the lower hull of its heights instead, also
    over the joints of its ways, and what joins it comes down with it. S: metres along each line for its points, verts: [(key, metres)]
    of the corners of each line, decks: [(line, width)], stop: joints that keep their height (ends of bridges and tunnels).
    Lowers the profiles Z; returns how many places."""
    from shapely import STRtree
    key = lambda c: (round(c[0], 1), round(c[1], 1)); at = {}; ends = {}; cut = [None] * len(Z); n = 0
    if not decks: return 0
    for i, V in enumerate(verts):
        for k, s in V: at.setdefault(k, []).append((i, s))
        for e, (k, _) in ((0, V[0]), (-1, V[-1])): ends.setdefault(k, []).append((i, e))
    dk = [g.buffer(w / 2 + .5, cap_style="flat") for g, w in decks]; de = [{key(g.coords[0]), key(g.coords[-1])} for g, _ in decks]; G = [shapely.LineString(c) for c in lines]; ia, ib = STRtree(dk).query(G, "intersects")

    def walk(i, k, way):
        """From point k of line i on, over the straightest joints: [(line, point)], metres from the start."""
        ch, D, far, used = [], [], 0., {i}
        while True:
            o = np.arange(k, len(Z[i])) if way > 0 else np.arange(k, -1, -1); d = far + np.abs(S[i][o] - S[i][o[0]]); m = d <= reach; ch += [(i, j) for j in o[m]]; D.append(d[m]); far = d[-1]; end = verts[i][-1 if way > 0 else 0][0]
            if far >= reach or end in stop: return ch, np.concatenate(D)
            c = lines[i][o]; q = c[-1] - c[max(0, len(c) - 6)]; q = q / max(np.hypot(*q), .01); nx = []
            for j, e in ends.get(end, []):
                if j in used: continue
                b = lines[j] if e == 0 else lines[j][::-1]; r = b[min(5, len(b) - 1)] - b[0]; nx.append((float(q @ r) / max(np.hypot(*r), .01), j, e))
            if not nx or max(nx)[0] < .8: return ch, np.concatenate(D)
            _, i, e = max(nx); used.add(i); k, way = (0, 1) if e == 0 else (len(Z[i]) - 1, -1)
    for i, j in zip(ia, ib):
        if len(Z[i]) < 2 or any(k in de[j] for k, _ in verts[i]): continue   # it leads onto the bridge
        x = G[i].intersection(dk[j])
        if x.is_empty or x.length < 1: continue
        k = int(np.clip(round(G[i].project(x.centroid) / max(S[i][-1], .1) * (len(Z[i]) - 1)), 0, len(Z[i]) - 1)); (ca, da), (cb, db) = walk(i, k, -1), walk(i, k, 1)
        ch = ca[::-1] + cb[1:]; d = np.concatenate([-da[::-1], db[1:]]); z = np.array([Z[a][b] for a, b in ch]); hull = []
        for p in zip(d, z):   # from below
            while len(hull) > 1 and (hull[-1][0] - hull[-2][0]) * (p[1] - hull[-2][1]) <= (hull[-1][1] - hull[-2][1]) * (p[0] - hull[-2][0]): hull.pop()
            hull.append(p)
        drop = np.minimum(z - np.interp(d, *np.array(hull).T), most)
        if drop.max() < .15: continue
        n += 1
        for (a, b), v in zip(ch, drop):
            if cut[a] is None: cut[a] = np.zeros(len(Z[a]))
            cut[a][b] = max(cut[a][b], v)
    todo = {a for a, c in enumerate(cut) if c is not None}
    for _ in range(6):   # what meets a lowered road meets it where it is now
        nxt = set()
        for a in todo:
            for k, s in verts[a]:
                if k in stop or len(at[k]) < 2: continue
                v = float(np.interp(s, S[a], cut[a]))
                if v < .05: continue
                for b, t in at[k]:
                    if b == a or len(Z[b]) < 2: continue
                    if cut[b] is None: cut[b] = np.zeros(len(Z[b]))
                    if np.interp(t, S[b], cut[b]) < v - .02: cut[b] = np.maximum(cut[b], v - fall * np.abs(S[b] - t)); nxt.add(b)
        todo = nxt
        if not todo: break
    for a, c in enumerate(cut):
        if c is None: continue
        for e in (0, -1):
            if verts[a][e][0] in stop: c = np.minimum(c, .08 * np.abs(S[a] - S[a][e]))
        Z[a] = Z[a] - c
    return n


def condition_roads(grid, dtm, roads, width, gaps=(), mouths=(), decks=(), sunk={}):
    """Flatten terrain across each carriageway to a smoothed longitudinal profile. gaps: the ends of bridges, mouths: of tunnels, decks: bridges, (line, width)."""
    if not roads: return dtm.astype(np.float32)   # a small island
    num = np.zeros(dtm.size); den = np.zeros(dtm.size); near = np.full(dtm.size, np.inf, np.float32)
    acc = []; C = []; Z = []; S = []; V = []
    for r in roads:
        L = r.g.length; n = max(2, int(L) + 1)
        s = np.linspace(0, L, n); c = np.array([p.coords[0][:2] for p in r.g.interpolate(s)]) if n < 4 else _interp(np.asarray(r.g.coords)[:, :2], s)
        q = np.asarray(r.g.coords)[:, :2]; S.append(s); V.append([((round(x, 1), round(y, 1)), t) for (x, y), t in zip(q.tolist(), np.concatenate([[0], np.cumsum(np.hypot(*np.diff(q, axis=0).T))]).tolist())])
        C.append(c); Z.append(np.array(grid.sample(dtm, c[:, 0], c[:, 1]), dtype=float))
    if gaps: print("  %d roads mended towards bridges" % approaches(C, Z, gaps))
    if mouths: print("  %d roads mended towards tunnels" % approaches(C, Z, mouths, -1))
    if sunk: sink(C, Z, mouths, sunk)
    if decks: print("  %d places where a road passes under a bridge made even" % below(C, S, Z, V, decks, set(gaps) | set(mouths)))
    for r, c, z in zip(roads, C, Z): acc.append((c, ndi.gaussian_filter1d(z, 7, mode="nearest"), width(r.t) / 2))
    P = np.concatenate([a[0] for a in acc]); Z = np.concatenate([a[1] for a in acc]); HW = np.concatenate([np.full(len(a[1]), a[2]) for a in acc])
    cx, cy = grid.px(P[:, 0], P[:, 1]); ix, iy = np.rint(cx).astype(int), np.rint(cy).astype(int); R = 5
    for dy in range(-R, R + 1):
        for dx in range(-R, R + 1):
            x, y = ix + dx, iy + dy; ok = (x >= 0) & (y >= 0) & (x < grid.w) & (y < grid.h)
            d = np.hypot(x - cx, y - cy) * RES; ok &= d < HW + 4
            k = (y[ok] * grid.w + x[ok]); w = np.exp(-(d[ok] / (.5 * HW[ok] + .5)) ** 2) + 1e-5
            num += np.bincount(k, w * Z[ok], dtm.size); den += np.bincount(k, w, dtm.size)
            np.minimum.at(near, k, (d[ok] - HW[ok]).astype(np.float32))
    a = np.clip((3.5 - near) / 2.5, 0, 1).reshape(dtm.shape); a = a * a * (3 - 2 * a)
    zr = np.where(den > 0, num / np.maximum(den, 1e-12), 0).reshape(dtm.shape); out = (dtm * (1 - a) + zr * a).astype(np.float32)
    return trenches(grid, out, acc, mouths) if mouths else out


def outward(lines, mouths, far):
    """The road that leads away from each mouth, over several ways if they are short: (mouth, [(way, order of its points, metres from the mouth)])."""
    key = lambda c: (round(c[0], 1), round(c[1], 1)); at = {}
    for i, c in enumerate(lines):
        for e in (0, -1): at.setdefault(key(c[e]), []).append((i, e))
    for g in mouths:
        for i, e in at.get(g, []):
            used = {i}; s = 0.; way = []
            while True:
                o = np.arange(len(lines[i])) if e == 0 else np.arange(len(lines[i]))[::-1]; c = lines[i][o]; d = s + np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))]); way.append((i, o, d)); s = d[-1]; end = key(c[-1])
                if s > far or end in mouths: break
                q = c[-1] - c[max(0, len(c) - 6)]; q = q / max(np.hypot(*q), .01); nx = []
                for j, f in at.get(end, []):
                    if j in used: continue
                    b = lines[j] if f == 0 else lines[j][::-1]; r = b[min(5, len(b) - 1)] - b[0]; nx.append((float(q @ r) / max(np.hypot(*r), .01), j, f))
                if not nx or max(nx)[0] < .8: break
                _, i, e = max(nx); used.add(i)
            yield g, way


def sink(lines, Z, mouths, sunk, far=90):
    """A mouth beside another tube has to lie as deep as that one: the road outside is led down to it. sunk: {mouth: height}."""
    for g, way in outward(lines, mouths, far):
        if g not in sunk: continue
        drop = float(Z[way[0][0]][way[0][1][0]]) - sunk[g]; L = min(far, way[-1][2][-1])
        if drop < .1 or L < 15: continue
        for i, o, d in way: t = np.clip(1 - d / L, 0, 1); Z[i][o] -= drop * t * t * (3 - 2 * t)


def trenches(grid, hgt, acc, mouths, far=150):
    """A way down to a tunnel close beside a street at ground level: inside its own lane only its own height counts, so that the
    slope up to the street stands beside the lane and not in it. acc: [(points about 1 m apart, heights, half width)]."""
    P = []; H = []; W = []; F = []; own = set()
    for g, way in outward([a[0] for a in acc], mouths, far):
        for i, o, d in way: k = d < far; c, z = acc[i][0][o][k], acc[i][1][o][k]; own.add(i); P.append(c); H.append(z); W.append(np.full(len(c), acc[i][2])); F.append(np.clip((far - d[k]) / 40, 0, 1))
        i, o, _ = way[0]; c = acc[i][0][o]
        if len(c) > 1: u = (c[0] - c[1]) / max(.1, np.hypot(*(c[0] - c[1]))); P.append(c[0] + u * np.arange(1, 5)[:, None]); H.append(np.full(4, acc[i][1][o[0]])); W.append(np.full(4, acc[i][2])); F.append(np.ones(4))   # a little way in
    if not P: return hgt
    P, H, W, F = np.concatenate(P), np.concatenate(H), np.concatenate(W), np.concatenate(F); O = np.concatenate([a[0] for i, a in enumerate(acc) if i not in own] or [np.zeros((0, 2))]); OW = np.concatenate([np.full(len(a[0]), a[2]) for i, a in enumerate(acc) if i not in own] or [np.zeros(0)])
    def cells(P, W, more):
        cx, cy = grid.px(P[:, 0], P[:, 1]); ix, iy = np.rint(cx).astype(int), np.rint(cy).astype(int); R = int(np.ceil((W.max() + more) / RES)) + 1; K = []; D = []; I = []
        for dy in range(-R, R + 1):
            for dx in range(-R, R + 1):
                x, y = ix + dx, iy + dy; d = np.hypot(x - cx, y - cy) * RES; ok = (x >= 0) & (y >= 0) & (x < grid.w) & (y < grid.h) & (d < W + more); K.append(y[ok] * grid.w + x[ok]); D.append(d[ok]); I.append(np.nonzero(ok)[0])
        return np.concatenate(K), np.concatenate(D), np.concatenate(I)
    K, D, I = cells(P, W, 2.6); cell, K = np.unique(K, return_inverse=True); lo = np.full(len(cell), np.inf); np.minimum.at(lo, K, D); edge = np.full(len(cell), np.inf); np.minimum.at(edge, K, D - W[I]); other = np.full(len(cell), np.inf)
    if len(O):   # cells of 2 m: a lane is only flat to its edge if the next cells are too, unless they are well inside the other street, which is wider and gives way
        near = spatial.cKDTree(P).query(O, distance_upper_bound=25)[0] < 25
        if near.any(): k, d, i = cells(O[near], OW[near], 2.6); q = np.searchsorted(cell, k); ok = (q < len(cell)) & (cell[np.minimum(q, len(cell) - 1)] == k); np.minimum.at(other, q[ok], (d - OW[near][i])[ok])
    w = np.exp(lo[K] ** 2 - D ** 2); t = np.bincount(K, w); z = np.bincount(K, w * H[I]) / t; f = np.bincount(K, w * F[I]) / t * ((edge < 1.3) | (edge < other + 1.4))
    lane = np.zeros(hgt.size, bool); lane[cell[(edge < 1.3) & (f > 0)]] = True; grid.lane = lane.reshape(hgt.shape)   # never covered again, see dig
    out = hgt.copy().ravel(); out[cell] = out[cell] * (1 - f) + z * f; return out.reshape(hgt.shape).astype(np.float32)

def leads(grid, hgt, lines, ends):
    """Height of the streets and tracks that lead to a bridge, where they meet it. What lies beside or below the end of the bridge
    pulls the ground there down, so it is the grade a little behind it that counts. {end: height}, only where that is higher."""
    key = lambda c: (round(c[0], 1), round(c[1], 1)); out = {}
    for l in lines:
        L = l.length
        if L < 13: continue
        for c, at in ((l.coords[0], lambda d: d), (l.coords[-1], lambda d: L - d)):
            if key(c) not in ends: continue
            p = [l.interpolate(at(d)) for d in (0, 7, 10, 13)]; z = grid.sample(hgt, np.array([q.x for q in p]), np.array([q.y for q in p])); g = float(np.clip((z[1] - z[3]) / 6, -.06, .06)); v = float(np.median(z[1:]) + g * 10)
            if v > z[0] + .1: out[key(c)] = max(out.get(key(c), -1e9), min(v, float(z[0]) + 6))
    return out


def bridge_ends(grid, hgt, decks, known={}, lines=()):
    """Height at both ends of each deck. Where a bridge is mapped as several ways, inner joints are interpolated from the
    abutments instead of being read off the ground far below."""
    key = lambda c: (round(c[0], 1), round(c[1], 1)); E = [(key(g.coords[0]), key(g.coords[-1]), g.length) for g, _ in decks]; deg = {}
    for i, (a, b, l) in enumerate(E): deg.setdefault(a, []).append((b, l)); deg.setdefault(b, []).append((a, l))
    z = {k: float(grid.sample(hgt, np.array([k[0]]), np.array([k[1]]))[0]) for k in deg}; z.update(leads(grid, hgt, lines, {k for k, v in deg.items() if len(v) == 1})); z.update({k: v for k, v in known.items() if k in z}); inner = [k for k, v in deg.items() if len(v) > 1 and k not in known]   # three where a bridge divides
    for _ in range(300):
        for k in inner: w = [1 / max(l, .1) for _, l in deg[k]]; z[k] = sum(q * z[n] for q, (n, _) in zip(w, deg[k])) / sum(w)
    return [(z[a], z[b]) for a, b, _ in E], {k for k in inner}


def lift_low(grid, hgt, decks, ends, walk, roads, need=4.5, thick=.8):
    """Footbridges whose ramps are missing from the elevation model lie flat on the road they cross. Gives those a level
    middle with room for traffic below and even ramps to both ends. Returns {deck index: [(distance, height), ...]}."""
    from shapely import STRtree
    tr = STRtree([g for g, _ in roads]); out = {}
    for i, ((g, w), (za, zb)) in enumerate(zip(decks, ends)):
        L = g.length; poly = g.buffer(w / 2, cap_style="flat"); lo, hi, z, worst = L, 0, -1e9, 99
        for j in tr.query(poly, "intersects"):
            u, rw = roads[j]; x = u.intersection(g)
            if x.is_empty or x.geom_type == "LineString": continue
            for p in getattr(x, "geoms", [x]):
                if p.geom_type != "Point": continue
                s = g.project(p)
                if s < 3 or s > L - 3: continue   # meets the road at its end, does not cross it
                q = u.project(p); ka, kb = max(0, q - w / 2 - 14), min(u.length, q + w / 2 + 14); e = [u.interpolate(v) for v in (ka, kb)]; ez = grid.sample(hgt, np.array([v.x for v in e]), np.array([v.y for v in e])); zr = float(ez[0] + (ez[1] - ez[0]) * (q - ka) / max(kb - ka, .1))   # the grade the road gets below the bridge
                room = need if walk[i] else 2.8; worst = min(worst, za + (zb - za) * s / L - thick - zr); lo, hi, z = min(lo, s - rw / 2 - 1), max(hi, s + rw / 2 + 1), max(z, zr + room + thick)
        if z < -1e8 or worst >= (3.6 if walk[i] else 2.2): continue
        lo, hi = max(1., lo), min(L - 1, hi); steep = max((z - za) / lo, (z - zb) / (L - hi)); ok = steep < (.6 if walk[i] else .3) or (walk[i] and worst < 1.8); print("  low bridge: %.1f m of room at %.0f,%.0f%s" % (worst, g.centroid.x, g.centroid.y, ", %s, steepest ramp %.0f %%%s" % ("path" if walk[i] else "road", steep * 100, "" if ok else ": TOO STEEP, left as it is")))
        if ok: out[i] = [(0, za), (lo, z), (hi, z), (L, zb)]
    return out


def clear_bridges(grid, hgt, decks, ends, inner, under):
    """Bank-to-bank decks: ways passing below keep an even grade through the opening and the ground is cut clear of the deck.
    decks: [(line, width)], under: [(line, half width)]. The elevation model leaves a hump of filled ground at many bridges."""
    from shapely import STRtree
    key = lambda c: (round(c[0], 1), round(c[1], 1))
    out = hgt.copy(); tr = STRtree([u[0] for u in under]); n = 0; dug = set()

    def paint(line, zf, hw, slope, floor):
        x0, y0, x1, y1 = line.bounds; m = hw + 6; (cx0, cx1), (cy0, cy1) = [np.sort(v) for v in grid.px(np.array([x0 - m, x1 + m]), np.array([y0 - m, y1 + m]))]
        X, Y = np.meshgrid(np.arange(max(0, int(cx0)), min(grid.w, int(cx1) + 2)), np.arange(max(0, int(cy0)), min(grid.h, int(cy1) + 2)))
        if not X.size: return
        ox, oy = grid.px(np.array([0., 1.]), np.array([0., 1.])); wx, wy = (X - ox[0]) / (ox[1] - ox[0]), (Y - oy[0]) / (oy[1] - oy[0])
        P = shapely.points(wx, wy); d = shapely.distance(P, line); s = shapely.line_locate_point(line, P); lim = zf(s) + np.maximum(0, d - hw) * slope
        k = d < hw + 5; cur = out[Y, X]; new = np.minimum(cur, lim); new = np.where(floor & (d < hw), np.maximum(new, zf(s) - .05), new); out[Y, X] = np.where(k, new, cur)
    for (g, w), (za, zb) in zip(decks, ends):
        poly = g.buffer(w / 2 + .5, cap_style="flat"); L = g.length
        for i in tr.query(poly, "intersects"):
            u, hw = under[i]; x = u.intersection(poly)
            if x.is_empty or x.length < 1: continue
            c = shapely.get_coordinates(x); t = shapely.line_locate_point(u, shapely.points(c)); a, b = max(0, t.min() - 14), min(u.length, t.max() + 14)
            if b - a < 6: continue
            q = [u.interpolate(v) for v in (a, b)]; z = grid.sample(hgt, np.array([v.x for v in q]), np.array([v.y for v in q])); seg = shapely.ops.substring(u, a, b); mid = shapely.line_locate_point(g, shapely.points(c)); deck = min(za + (zb - za) * float(v) / max(L, .1) for v in (mid.min(), mid.max()))
            z = np.minimum(z, deck - .9); paint(seg, lambda s, z=z, l=seg.length: z[0] + (z[1] - z[0]) * s / l, hw, .7, True); n += 1
            if not {key(u.coords[0]), key(u.coords[-1])} & {key(g.coords[0]), key(g.coords[-1])}: dug.add(i)
        ka, kb = [(round(c[0], 1), round(c[1], 1)) in inner for c in (g.coords[0], g.coords[-1])]
        paint(g, lambda s: za + (zb - za) * s / L - np.minimum(.9, .35 * np.minimum(np.where(ka, 9, s), np.where(kb, 9, L - s))), w / 2 + .8, 1.2, False)
    # the bank a street comes up to its bridge on is not dug away with the opening beside it, as far as no street lies below
    E = {key(g.coords[e]) for g, _ in decks for e in (0, -1)} - inner; bank = []; to = {key(g.coords[e]): z[e] for (g, _), z in zip(decks, ends) for e in (0, -1)}
    for u, hw in under:
        L = u.length
        for c, x, y, back in ((u.coords[0], 0, min(L, 15), False), (u.coords[-1], max(0, L - 15), L, True)):
            if key(c) in E: bank.append((shapely.ops.substring(u, x, y), hw, back, to[key(c)]))
    if bank:
        low = [under[i][0].buffer(under[i][1], cap_style="flat") for i in sorted(dug)]; m = grid.mask([g.buffer(hw, cap_style="flat") for g, hw, *_ in bank]); no = grid.mask(low) if low else np.zeros(m.shape, bool); m &= ~no
        out[m] = np.maximum(out[m], hgt[m]); was = out.copy()
        for g, hw, back, z0 in bank:   # and it meets the deck at the height the deck has
            l = shapely.LineString(np.asarray(g.coords)[::-1]) if back else g
            if l.length < 6: continue
            far = min(l.length, 8.); q = l.interpolate(far); z1 = float(grid.sample(was, np.array([q.x]), np.array([q.y]))[0])
            if abs(z1 - z0) < 1.2: paint(shapely.ops.substring(l, 0, far), lambda s, far=far, z0=z0, z1=z1: z0 + (z1 - z0) * s / far, hw, .7, True)
        out[no] = was[no]
    return out, n


def _interp(c, s):
    d = np.concatenate([[0], np.cumsum(np.hypot(*np.diff(c, axis=0).T))]); return np.column_stack([np.interp(s, d, c[:, 0]), np.interp(s, d, c[:, 1])])


def classes(grid, feats, sea, watermask):
    """Ground classes painted in priority order from OSM land use."""
    im = Image.new("L", (grid.w, grid.h), GRASS); sel = []
    order = [("landuse", {"residential": LAWN, "farmland": CROP0, "farmyard": FARMYARD, "industrial": YARD, "commercial": YARD, "retail": YARD,
                          "allotments": LAWN, "cemetery": LAWN, "recreation_ground": LAWN, "railway": GRAVEL, "construction": DIRT, "plant_nursery": DIRT}),
             ("place", {"square": PAVED}),
             ("leisure", {"park": LAWN, "garden": LAWN, "sports_centre": LAWN}),
             ("landuse", {"meadow": MEADOW, "grass": LAWN, "forest": FOREST, "basin": WETLAND, "greenfield": MEADOW, "flowerbed": DIRT}),
             ("natural", {"wood": FOREST, "scrub": SCRUB, "grassland": MEADOW, "heath": SCRUB, "wetland": WETLAND, "beach": SAND, "sand": SAND}),
             ("leisure", {"pitch": PITCH, "playground": SAND, "track": DIRT})]
    for key, m in order:
        for f in sorted((f for f in feats if f.kind == "area" and f.t.get(key) in m), key=lambda f: -f.g.area):
            v = m[f.t[key]]
            if v == CROP0: v += abs(f.id) * 2654435761 % 4294967296 >> 29
            grid.draw(im, [f.g], v)
    a = np.array(im); a[watermask] = WATERBED
    return a
