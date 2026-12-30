"""Region definition and coordinate systems.

A place in the world is a UTM zone and E, N in metres; a tile is a 500 m square, a zone and floor(E/500), floor(N/500).
Zone 32 on ETRS89 (EPSG:25832), the Danish national standard, serves all of Denmark; elsewhere a place belongs to
the zone of its longitude. South of the equator the number is negative. A program works in one zone at a time, that
of the region it loaded: TO_UTM and TO_LL follow. The game does the same sums in DkGeo.cpp (-DkGeo compares).
"""
import json, math, os
from pathlib import Path
from pyproj import Transformer

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "data"
CACHE = DATA / "cache"
SCRATCH = Path(os.environ.get("DK_SCRATCH") or CACHE / "regions")  # working files; in memory if the disk is slow
WORLD = Path(os.environ.get("DK_WORLD") or DATA / "world")  # somewhere else for trials
TILE = 500
ZONE = 32


def home_zone(lat, lon):
    if 54.5 < lat < 57.8 and 8 < lon < 15.25 and not (lon > 12.75 and lat > 55.3): return 32  # Denmark with Bornholm; Scania goes to 33
    z = min(max(math.floor((lon + 180) / 6) + 1, 1), 60); return -z if lat < 0 else z


def crs(zone=None):
    z = zone or ZONE; return f"EPSG:{25800 + z}" if 28 <= z <= 37 else f"EPSG:{32600 + z if z > 0 else 32700 - z}"


def tile_file(tx, ty, zone=None):
    z = zone or ZONE; return f"{tx}_{ty}" if z == 32 else f"{z}/{tx}_{ty}"  # the first map had no zones in its names


class _Way:
    def __init__(self, out): self.out, self.made = out, {}

    def transform(self, x, y):
        t = self.made.get(ZONE) or self.made.setdefault(ZONE, Transformer.from_crs("EPSG:4326", crs(), always_xy=True) if self.out else Transformer.from_crs(crs(), "EPSG:4326", always_xy=True))
        return t.transform(x, y)


TO_UTM, TO_LL = _Way(True), _Way(False)  # (longitude, latitude) <-> (E, N)


class Region:
    def __init__(self, name, e0, n0, e1, n1, spawn=None):
        self.name, self.zone, self.dem_z, self.known, self.high, self.shared = name, ZONE, 16, {}, {}, None  # the last three: see atlas.py
        # snap outwards to whole tiles
        self.e0, self.n0 = (math.floor(v / TILE) * TILE for v in (e0, n0))
        self.e1, self.n1 = (math.ceil(v / TILE) * TILE for v in (e1, n1))
        self.spawn = spawn

    @classmethod
    def load(cls, spec):
        p = Path(spec)
        if not p.exists():
            p = ROOT / "pipeline" / "regions" / f"{spec}.json"
        d = json.loads(p.read_text(encoding="utf-8"))
        global ZONE
        lat, lon = d["center"] if "center" in d else ((d["bbox"][0] + d["bbox"][2]) / 2, (d["bbox"][1] + d["bbox"][3]) / 2)
        ZONE = d.get("zone") or home_zone(lat, lon)
        if "bbox" in d:  # [south, west, north, east]
            s, w, n, e = d["bbox"]
            xs, ys = TO_UTM.transform([w, e, w, e], [s, s, n, n])
            return cls(d["name"], min(xs), min(ys), max(xs), max(ys), d.get("spawn"))
        x, y = TO_UTM.transform(lon, lat)
        x, y = round(x / TILE) * TILE, round(y / TILE) * TILE
        w, h = (v * 500 for v in d["size_km"])
        return cls(d["name"], x - w, y - h, x + w, y + h, d.get("spawn"))

    def latlon_bbox(self, margin=0):
        e0, n0, e1, n1 = self.e0 - margin, self.n0 - margin, self.e1 + margin, self.n1 + margin
        xs, ys = TO_LL.transform([e0, e1, e0, e1], [n0, n0, n1, n1])
        return min(ys), min(xs), max(ys), max(xs)  # s, w, n, e

    def tiles(self):
        return [(x, y) for y in range(self.n0 // TILE, self.n1 // TILE)
                for x in range(self.e0 // TILE, self.e1 // TILE)]

    @property
    def cache(self):
        p = SCRATCH / self.name
        p.mkdir(parents=True, exist_ok=True)
        return p
