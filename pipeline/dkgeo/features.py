"""Parse OSM elements into projected shapely features."""
import numpy as np, shapely
from shapely.geometry import LineString, Polygon, Point, MultiPolygon
from shapely.ops import polygonize, unary_union, linemerge
from .region import TO_UTM

AREA_KEYS = {"building", "landuse", "natural", "leisure", "amenity", "water", "man_made", "shop", "place", "tourism"}


class F:
    """One feature: g = shapely geometry (EPSG:25832), t = tags, kind = point|line|area."""
    __slots__ = ("id", "kind", "t", "g", "nodes")

    def __init__(self, id, kind, t, g, nodes=None):
        self.id, self.kind, self.t, self.g, self.nodes = id, kind, t, g, nodes


def polys(g):
    """All non-empty polygons of any geometry."""
    if g is None or g.is_empty: return []
    if g.geom_type == "Polygon": return [g]
    if hasattr(g, "geoms"): return [p for q in g.geoms for p in polys(q)]
    return []


def lines(g):
    if g is None or g.is_empty: return []
    if g.geom_type in ("LineString", "LinearRing"): return [g] if g.length > 0 else []
    if hasattr(g, "geoms"): return [p for q in g.geoms for p in lines(q)]
    return []


def parse(elements):
    coords = []; spans = {}

    def add(key, geom):
        pts = geom.tolist() if isinstance(geom, np.ndarray) else [(p["lon"], p["lat"]) for p in geom if p]
        spans[key] = (len(coords), len(coords) + len(pts)); coords.extend(pts)

    for el in elements:
        k = (el["type"], el["id"])
        if el["type"] == "node": add(k, [el])
        elif el["type"] == "way" and "geometry" in el: add(k, el["geometry"])
        elif el["type"] == "relation":
            for i, m in enumerate(el.get("members", [])):
                if m["type"] == "way" and m.get("geometry") is not None and len(m["geometry"]): add((k, i), m["geometry"])
    a = np.array(coords, float).reshape(-1, 2); xy = np.column_stack(TO_UTM.transform(a[:, 0], a[:, 1]))
    out = []
    for el in elements:
        k = (el["type"], el["id"]); t = el.get("tags", {})
        if el["type"] == "node":
            out.append(F(el["id"], "point", t, Point(xy[spans[k][0]]), [el["id"]]))
        elif el["type"] == "way" and k in spans:
            c = xy[slice(*spans[k])]
            if len(c) < 2 or not t: continue
            closed = len(c) >= 4 and np.allclose(c[0], c[-1], atol=1e-3)
            area = closed and t.get("area") != "no" and (
                bool(AREA_KEYS & t.keys()) and "highway" not in t and "barrier" not in t
                or t.get("area") == "yes" or t.get("railway") == "platform")
            if t.get("natural") in ("coastline", "tree_row", "cliff"): area = False
            if area:
                g = Polygon(c)
                if not g.is_valid: g = shapely.make_valid(g)
                for p in polys(g): out.append(F(el["id"], "area", t, p))
            else:
                out.append(F(el["id"], "line", t, LineString(c), el.get("nodes")))
        elif el["type"] == "relation" and t.get("type") == "multipolygon":
            ring = {"outer": [], "inner": []}
            for i, m in enumerate(el["members"]):
                if (k, i) in spans:
                    c = xy[slice(*spans[(k, i)])]
                    if len(c) > 1: ring["inner" if m.get("role") == "inner" else "outer"].append(LineString(c))
            o = unary_union(list(polygonize(unary_union(ring["outer"])))) if ring["outer"] else None
            if o is None or o.is_empty: continue
            if ring["inner"]:
                o = o.difference(unary_union(list(polygonize(unary_union(ring["inner"])))))
            for p in polys(o): out.append(F(-el["id"], "area", t, p))
    return out


def sea_polygon(feats, box):
    """Sea = the parts of the region to the right of OSM coastlines (land is on the left)."""
    cl = [f.g for f in feats if f.kind == "line" and f.t.get("natural") == "coastline"]
    if not cl: return None
    cl = [l for g in cl for l in lines(g.intersection(box))]
    pieces = list(polygonize(unary_union([box.exterior] + cl)))
    sea = []
    for p in pieces:
        score = 0
        for l in cl:
            m = l.length / 2
            a, b = l.interpolate(max(0, m - .5)), l.interpolate(min(l.length, m + .5))
            dx, dy = b.x - a.x, b.y - a.y; n = max(1e-9, (dx * dx + dy * dy) ** .5)
            r = Point((a.x + b.x) / 2 + dy / n * .3, (a.y + b.y) / 2 - dx / n * .3)
            q = Point((a.x + b.x) / 2 - dy / n * .3, (a.y + b.y) / 2 + dx / n * .3)
            score += p.contains(r) * l.length - p.contains(q) * l.length
        if score > 0: sea.append(p)
    return unary_union(sea) if sea else None
