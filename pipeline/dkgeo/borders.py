"""Exact outlines of countries from OpenStreetMap, for dkgeo.lands. Of each extract only the borders are needed:

    osmium tags-filter -o <folder>/<name>.osm.pbf <name>.osm.pbf r/admin_level=2
    python -m dkgeo.borders <folder> <osm_borders.json> [--lands DK,DE,PL,UA]

A country cut up into several extracts (Germany) is put together again. The outlines include the sea up to 12 miles."""
import argparse, json, time
from pathlib import Path
import osmium
from shapely.geometry import LineString, mapping
from shapely.ops import polygonize, unary_union


class Ways(osmium.SimpleHandler):
    def __init__(s, lands, ids=None): super().__init__(); s.lands, s.ids, s.want, s.got = lands, ids, {}, {}

    def relation(s, r):
        c = r.tags.get("ISO3166-1") or r.tags.get("ISO3166-1:alpha2")
        if s.ids is None and r.tags.get("boundary") == "administrative" and c in s.lands: s.want.setdefault(c, set()).update(m.ref for m in r.members if m.type == "w" and m.role in ("outer", "inner", ""))

    def way(s, w):
        if s.ids and w.id in s.ids and w.id not in s.got:
            try: s.got[w.id] = [(n.lon, n.lat) for n in w.nodes]
            except osmium.InvalidLocationError: pass


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("folder"); ap.add_argument("to"); ap.add_argument("--lands", default="DK,DE,PL,UA"); a = ap.parse_args(); t0 = time.time(); files = sorted(map(str, Path(a.folder).glob("*.pbf")))
    A = Ways(set(a.lands.split(",")))
    for f in files: A.apply_file(f)
    B = Ways(A.lands, set().union(*A.want.values()))
    for f in files: B.apply_file(f, locations=True)
    out = []
    for c, ids in A.want.items():
        g = unary_union(list(polygonize(unary_union([LineString(B.got[i]) for i in ids if len(B.got.get(i, ())) > 1])))); print(c, len(ids), "ways,", len(ids - B.got.keys()), "missing,", g.geom_type, [round(v, 2) for v in g.bounds])
        out.append(dict(type="Feature", properties=dict(ISO_A2=c), geometry=mapping(g.simplify(.0002))))
    Path(a.to).write_text(json.dumps(dict(type="FeatureCollection", features=out)), "utf-8"); print(f"{time.time() - t0:.0f} s")
