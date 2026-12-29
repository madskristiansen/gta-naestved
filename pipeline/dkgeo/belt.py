"""One country file for a road through many: from the extracts a plan names ("from": ["hessen", ...], data/cache/pbf) only what
lies around the roads of the plan is taken, and joined into data/cache/pbf/<plan>.osm.pbf, which atlas.py then reads like any other
country. Whole countries would not fit in the memory of the machine.

    python -m dkgeo.belt <plan>
"""
import gc, json, subprocess, sys, time
import numpy as np
from . import atlas as A, region as RG
from .region import ROOT, TILE

EDGE = 3   # tiles more than what can be seen


def part(name, plan, mask, o):
    """What an extract has in the mask, whole ways and areas, as a file of its own."""
    import osmium
    p = A.PBF / f"{plan}.{name}.pbf"
    if p.exists(): return p
    src = str(A.PBF / f"{name}.osm.pbf"); t0 = time.time(); ids = osmium.IdTracker(); own = set()

    def inside(ll):
        x, y = A.TO_UTM.transform(ll[:, 0], ll[:, 1]); i, j = (np.floor(np.asarray(x) / TILE).astype(int) - o[0]), (np.floor(np.asarray(y) / TILE).astype(int) - o[1])
        ok = (i >= 0) & (j >= 0) & (i < mask.shape[0]) & (j < mask.shape[1]); return bool(mask[i[ok], j[ok]].any())
    # the extract's box in degrees throws out most without a projection
    k = np.argwhere(mask); c = [A.TO_LL.transform((i + o[0]) * TILE, (j + o[1]) * TILE) for i, j in k[:: max(1, len(k) // 4000)]]; G = 40; near = {(int(x * G) + a, int(y * G) + b) for x, y in c for a in (-1, 0, 1) for b in (-1, 0, 1)}
    for w in A.files(name, osmium.osm.WAY).with_filter(osmium.filter.EmptyTagFilter()):
        n = w.nodes; m = len(n); sea = w.tags.get("natural") == "coastline"
        if not sea and not any((int(q.lon * G), int(q.lat * G)) in near for q in (n[i].location for i in {0, m // 2, m - 1}) if q.valid()) and m < 60: continue
        g = A.coords(w)
        if len(g) and (sea or inside(g)): ids.add_way(w.id); own.add(w.id)
    for r in osmium.FileProcessor(src, osmium.osm.RELATION).with_filter(osmium.filter.TagFilter(("type", "multipolygon"))):   # areas with a tagged or untagged rim that touches
        if len(r.tags) > 1 and "boundary" not in r.tags and len(r.members) < 1500: own.add(-r.id)
    rel = [r for r in own if r < 0]; ways = {}
    for r in osmium.FileProcessor(src, osmium.osm.RELATION).with_filter(osmium.filter.IdFilter([-r for r in rel])):
        for x in r.members:
            if x.type == "w": ways.setdefault(x.ref, []).append(r.id)
    good = set()
    for w in A.files(name, osmium.osm.WAY).with_filter(osmium.filter.IdFilter(list(ways))):
        if w.id in own or (len(g := A.coords(w)) and inside(g)): good.update(ways[w.id])
    for i in good: ids.add_relation(i)
    pts = [(n.id, n.lon, n.lat) for n in osmium.FileProcessor(src, osmium.osm.NODE).with_filter(osmium.filter.EmptyTagFilter()) if (int(n.lon * G), int(n.lat * G)) in near]
    if pts:
        a = np.array([q[1:] for q in pts]); x, y = A.TO_UTM.transform(a[:, 0], a[:, 1]); i, j = np.floor(x / TILE).astype(int) - o[0], np.floor(y / TILE).astype(int) - o[1]; ok = (i >= 0) & (j >= 0) & (i < mask.shape[0]) & (j < mask.shape[1]); ok[ok] = mask[i[ok], j[ok]]
        for q, y_ in zip(pts, ok):
            if y_: ids.add_node(q[0])
    ids.complete_backward_references(src, relation_depth=1); t = p.with_suffix(".part.pbf"); t.unlink(missing_ok=True); n = 0
    with osmium.SimpleWriter(str(t)) as out:
        for e in osmium.FileProcessor(src).with_filter(ids.id_filter()): out.add(e); n += 1
    t.replace(p); A.say(name, n, "things,", p.stat().st_size >> 20, "MB,", round(time.time() - t0), "s"); return p


def mask_of(plan):
    """The tiles the plan needs, and some around them. Only the larger roads are read for finding the way: a whole continent's small ones would fill the memory."""
    P = json.loads((ROOT / "pipeline/atlas" / f"{plan}.json").read_text("utf-8")); RG.ZONE = P["zone"]; f = A.WORK / f"{plan}.mask.npz"; sig = json.dumps(P, sort_keys=True)
    if f.exists() and str((d := np.load(f))["sig"]) == sig: return P, d["mask"], d["o"]
    seen, roads = set(), []; tags = ("highway", "ref", "int_ref", "maxspeed", "oneway", "junction")
    for n in P["from"]:
        S = A.scan(n); k = 0
        for id, t, ids, ll in S["main"]:
            if id not in seen and t["highway"].split("_")[0] in ("motorway", "trunk", "primary"): seen.add(id); k += 1; roads.append((id, {a: t[a] for a in tags if a in t}, ids.copy(), ll.copy()))
        A.say(n, k, "roads"); del S; gc.collect()
    full, far = A.tiles(P, roads); k = np.array(sorted(far)); o = k.min(0) - EDGE; mask = np.zeros(k.max(0) - o + EDGE + 1, bool)
    for a in range(-EDGE, EDGE + 1):
        for b in range(-EDGE, EDGE + 1): mask[k[:, 0] - o[0] + a, k[:, 1] - o[1] + b] = True
    A.say(P["name"], len(full), "tiles in full,", len(far) - len(full), "around them"); np.savez_compressed(f, mask=mask, o=o, sig=sig); return P, mask, o


def main(plan, only=None):
    """Each country in a process of its own, so that its memory is given back."""
    import osmium
    if only: P, mask, o = mask_of(plan); part(only, plan, mask, o); return
    lock = open(A.WORK / f"{plan}.lock", "w")   # two at a time would write the same files; the system lets go of it when we end
    try:
        if sys.platform == "win32": import msvcrt; msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
        else: import fcntl; fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError: sys.exit(f"{plan} is being made already")
    me = [sys.executable, "-u", "-m", "dkgeo.belt", plan]; subprocess.run([*me, "mask"], check=True); P = json.loads((ROOT / "pipeline/atlas" / f"{plan}.json").read_text("utf-8"))
    for n in P["from"]: subprocess.run([*me, n], check=True)
    f = A.PBF / f"{plan}.osm.pbf"; t = f.with_suffix(".part.pbf"); t.unlink(missing_ok=True)
    with osmium.SimpleWriter(str(t)) as out:   # the same thing may be in two neighbours: once is enough
        for e in osmium.zip_processors(*[osmium.FileProcessor(str(A.PBF / f"{plan}.{n}.pbf")) for n in P["from"]]): out.add(next(x for x in e if x is not None))
    t.replace(f); A.say(f.name, f.stat().st_size >> 20, "MB")


if __name__ == "__main__": mask_of(sys.argv[1]) if sys.argv[2:] == ["mask"] else main(*sys.argv[1:3])
