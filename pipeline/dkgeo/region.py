"""Region definition and coordinate systems.

Authoritative world coordinates are ETRS89 / UTM 32N (EPSG:25832), metres - the Danish
national standard. Tiles are 500 m squares addressed by floor(E/500), floor(N/500).
"""
import json, math
from pathlib import Path
from pyproj import Transformer

ROOT = Path(__file__).resolve().parents[2]
DATA = ROOT / "data"
CACHE = DATA / "cache"
WORLD = DATA / "world"
CRS = "EPSG:25832"
TILE = 500
TO_UTM = Transformer.from_crs("EPSG:4326", CRS, always_xy=True)
TO_LL = Transformer.from_crs(CRS, "EPSG:4326", always_xy=True)


class Region:
    def __init__(self, name, e0, n0, e1, n1, spawn=None):
        self.name = name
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
        if "bbox" in d:  # [south, west, north, east]
            s, w, n, e = d["bbox"]
            xs, ys = TO_UTM.transform([w, e, w, e], [s, s, n, n])
            return cls(d["name"], min(xs), min(ys), max(xs), max(ys), d.get("spawn"))
        lat, lon = d["center"]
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
        p = CACHE / "regions" / self.name
        p.mkdir(parents=True, exist_ok=True)
        return p
