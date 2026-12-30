"""One map of whole countries. The continent is a fixed net of squares of 100 x 100 km. What each country's file (data/cache/pbf) has in a
square, and 20 km around it, is laid into that square; where countries meet, a square has both, and is made once with everything.
Which countries belong to the map is in pipeline/atlas/land.json, in the order they were added. A new one makes only its own cells
and those at its borders. atlas.py builds the cells; the blocks have the same names and places as always.

    python -m dkgeo.land sort                    lays the countries' files into the squares
    python -m dkgeo.land make --lanes 3 --workers 8      builds what is missing, nearest to the home map first
    python -m dkgeo.land one 6_61                one square
    python -m dkgeo.land look                    what there is to do
Needs the program "osmium" (osmium-tool), from the path or the variable OSMIUM. Run it in Linux: the countries are large.
"""
import argparse, json, math, os, pickle, shutil, subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from . import atlas as A, region as RG
from .region import ROOT, TILE

SIDE, EDGE = 100000, 20000
AT_ONCE = 6
BOX = A.PBF.parent / "squares"; OSMIUM = os.environ.get("OSMIUM", "osmium")


def plan(): P = json.loads((ROOT / "pipeline/atlas/land.json").read_text("utf-8")); RG.ZONE = P["zone"]; return P


def extracts(P): return {f: c for c, fs in P["countries"] for f in fs}   # file -> country


def osm(*a): return subprocess.run([OSMIUM, *map(str, a)], check=True, capture_output=True, text=True).stdout


def ring(s):
    """A square with its edge, in degrees. Its sides are bent there, so they get points on the way."""
    x0, y0, x1, y1 = s[0] * SIDE - EDGE, s[1] * SIDE - EDGE, (s[0] + 1) * SIDE + EDGE, (s[1] + 1) * SIDE + EDGE; f = np.linspace(0, 1, 9)[:-1]; o = f * 0
    x = np.concatenate([x0 + (x1 - x0) * f, o + x1, x1 - (x1 - x0) * f, o + x0, [x0]]); y = np.concatenate([o + y0, y0 + (y1 - y0) * f, o + y1, y1 - (y1 - y0) * f, [y0]])
    return [[round(a, 6), round(b, 6)] for a, b in zip(*A.TO_LL.transform(x, y))]


def sort(name):
    """Lays one file into its squares, in one go: whole ways, whole areas."""
    src = A.PBF / f"{name}.osm.pbf"; mark = BOX / f"{name}.json"; st = src.stat(); sig = [st.st_size, int(st.st_mtime), SIDE, EDGE]
    if mark.exists() and json.loads(mark.read_text())["sig"] == sig: return
    t0 = time.time(); w, s, e, n = map(float, osm("fileinfo", "-g", "header.boxes", src).strip().splitlines()[0].strip("()").split(",")); f = np.linspace(0, 1, 30); X, Y = A.TO_UTM.transform(*(g.ravel() for g in np.meshgrid(w + (e - w) * f, s + (n - s) * f)))
    q = [(i, j) for i in range(math.floor(min(X) / SIDE), math.floor(max(X) / SIDE) + 1) for j in range(math.floor(min(Y) / SIDE), math.floor(max(Y) / SIDE) + 1)]; tmp = BOX / f"{name}.tmp"; shutil.rmtree(tmp, ignore_errors=True); tmp.mkdir(parents=True)
    for k in range(0, len(q), AT_ONCE):   # each square costs memory for the numbers of all its points
        (tmp / "c.json").write_text(json.dumps(dict(directory=str(tmp), extracts=[dict(output=f"{i}_{j}.osm.pbf", polygon=[ring((i, j))]) for i, j in q[k:k + AT_ONCE]])))
        osm("extract", "-c", tmp / "c.json", "-s", "smart", "-S", "types=multipolygon", "--overwrite", src)
    got = []
    for i, j in q:
        p = tmp / f"{i}_{j}.osm.pbf"; d = BOX / f"{i}_{j}"
        if p.stat().st_size < 2000: continue   # nothing but a header
        d.mkdir(exist_ok=True); p.replace(d / f"{name}.osm.pbf"); got.append(f"{i}_{j}")
    shutil.rmtree(tmp); mark.write_text(json.dumps(dict(sig=sig, squares=got))); A.say(name, "lies in", len(got), "squares,", round(time.time() - t0), "s")


def squares(P):
    """{square: [files]}, only for files that have been sorted, nearest to home first."""
    Q = {}
    for n in extracts(P):
        m = BOX / f"{n}.json"
        for s in json.loads(m.read_text())["squares"] if m.exists() else []: Q.setdefault(tuple(map(int, s.split("_"))), []).append(n)
    _, x0, y0, x1, y1 = A.HOME; return dict(sorted(Q.items(), key=lambda k: math.hypot((k[0][0] + .5) * SIDE - (x0 + x1) / 2, (k[0][1] + .5) * SIDE - (y0 + y1) / 2)))


def one(s, files, P, workers, look=False):
    name = f"sq_{s[0]}_{s[1]}"; E = extracts(P); D = BOX / f"{s[0]}_{s[1]}"; f = A.PBF / f"{name}.osm.pbf"; mark = A.WORK / f"{name}.ready"; sig = json.dumps([[n, int((D / f"{n}.osm.pbf").stat().st_mtime)] for n in files]); made = f"{A.RULES} {sig}"
    if mark.exists() and mark.read_text() == made and not look: A.say(name, "is made"); return 0
    if not f.exists() or not (A.WORK / f"{name}.from").exists() or (A.WORK / f"{name}.from").read_text() != sig:
        for x in ("scan.pkl", "lived.pkl"): (A.WORK / f"{name}.{x}").unlink(missing_ok=True)
        if len(files) == 1: f.unlink(missing_ok=True); f.symlink_to((D / f"{files[0]}.osm.pbf").resolve())   # it may be on another disk
        else:   # the same thing may be in two neighbours, and in two versions if their files are of different days: the newest counts
            h = f.with_suffix("").with_suffix(".osh.pbf"); osm("merge", "--overwrite", "-o", h, *(D / f"{n}.osm.pbf" for n in files)); osm("time-filter", "--overwrite", "-o", f, h); h.unlink()
        A.WORK.mkdir(parents=True, exist_ok=True); (A.WORK / f"{name}.from").write_text(sig)
    S = A.scan(name); L = A.lived(name)
    if len({E[n] for n in files}) == 1: A.COUNTRY = E[files[0]]
    else:   # which bridges and tunnels are in which country; on a border the first has it
        import osmium
        A.COUNTRY = {}
        for n in files:
            for w in osmium.FileProcessor(str(D / f"{n}.osm.pbf"), osmium.osm.WAY).with_filter(osmium.filter.KeyFilter("bridge", "tunnel")): A.COUNTRY.setdefault(w.id, E[n])
    z, *h = A.HOME; x, y = s[0] * SIDE // TILE, s[1] * SIDE // TILE; m = SIDE // TILE; mine = lambda k: x <= k[0] < x + m and y <= k[1] < y + m and not (RG.ZONE == z and h[0] <= k[0] * TILE < h[2] and h[1] <= k[1] * TILE < h[3])
    full, far = ({k for k in A.around(L, n) if mine(k)} for n in (1, 9)) if L else (set(), set()); have = {}
    for p in A.WORK.glob("*.done.json"):   # what a plan or a neighbour has made with the very same tiles need not be made again
        if p.name != f"{name}.done.json": have |= json.loads(p.read_text())
    if not far: lost = 0
    else: lost = A.make(name, name, name, S, full, far, workers, look=look, have=have)
    if not lost and not look:
        mark.write_text(made)
        for x in (f, A.WORK / f"{name}.scan.pkl", A.WORK / f"{name}.lived.pkl"): x.unlink(missing_ok=True)
    return lost


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("what", choices=["sort", "make", "one", "look"]); ap.add_argument("square", nargs="?"); ap.add_argument("--lanes", type=int, default=3); ap.add_argument("--workers", type=int, default=8); ap.add_argument("--only", help="squares, 6_61,6_60"); ap.add_argument("--country", help="dk: only the squares that have some of it"); a = ap.parse_args(); P = plan(); BOX.mkdir(parents=True, exist_ok=True)
    if a.what == "sort":
        with ThreadPoolExecutor(1) as ex: list(ex.map(sort, [n for n in extracts(P) if (A.PBF / f"{n}.osm.pbf").exists()]))
        A.say(len(squares(P)), "squares have something in them"); return
    Q = squares(P)
    if a.what in ("one", "look") and a.square: s = tuple(map(int, a.square.split("_"))); raise SystemExit(1 if one(s, Q[s], P, a.workers, a.what == "look") else 0)
    if a.only: Q = {s: f for s, f in Q.items() if f"{s[0]}_{s[1]}" in a.only.split(",")}
    if a.country: E = extracts(P); Q = {s: f for s, f in Q.items() if a.country in [E[n] for n in f]}
    if a.what == "look": A.say(len(Q), "squares,", sum((m := A.WORK / f"sq_{x}_{y}.ready").exists() and m.read_text().startswith(f"{A.RULES} ") for x, y in Q), "made:", *(f"{x}_{y}" for x, y in Q)); return

    def lane(s):
        n = f"{s[0]}_{s[1]}"; t0 = time.time(); (A.WORK / "log").mkdir(parents=True, exist_ok=True)
        for k in range(2):   # a second try: what was made the first time is kept
            with open(A.WORK / "log" / f"{n}.log", "a") as o: c = subprocess.run([sys.executable, "-u", "-m", "dkgeo.land", "one", n, "--workers", str(a.workers)], stdout=o, stderr=o).returncode
            if not c: break
        A.say("square", n, "FAILED" if c else "done", f"{(time.time() - t0) / 60:.0f} min"); return c
    with ThreadPoolExecutor(a.lanes) as ex: bad = sum(map(bool, ex.map(lane, Q)))
    A.index()
    if bad: raise SystemExit(f"{bad} squares failed")


if __name__ == "__main__": main()
