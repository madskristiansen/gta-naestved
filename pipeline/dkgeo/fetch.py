"""Download raw geodata (cached): OSM via Overpass, DHM/Terraen LiDAR terrain via Mapterhorn."""
import gzip, json, math, time, sys
from concurrent.futures import ThreadPoolExecutor
import requests
from .region import Region, CACHE

UA = {"User-Agent": "geo-tile-pipeline/0.1"}
OVERPASS = ["https://overpass-api.de/api/interpreter", "https://overpass.kumi.systems/api/interpreter"]
DEM_URL = "https://tiles.mapterhorn.com/{z}/{x}/{y}.webp"
DEM_Z = 16  # 512 px tiles -> ~0.68 m/px at 55N
MARGIN = 60


def merc_px(lon, lat, z=DEM_Z, size=512):
    n = 2 ** z * size
    return (lon + 180) / 360 * n, (1 - math.asinh(math.tan(math.radians(lat))) / math.pi) / 2 * n


def dem_path(z, x, y):
    return CACHE / "dem" / str(z) / str(x) / f"{y}.webp"


def fetch_dem(region):
    s, w, n, e = region.latlon_bbox(MARGIN)
    x0, y0 = merc_px(w, n); x1, y1 = merc_px(e, s)
    jobs = [(x, y) for x in range(int(x0 // 512), int(x1 // 512) + 1)
            for y in range(int(y0 // 512), int(y1 // 512) + 1)
            if not dem_path(DEM_Z, x, y).exists()]
    print(f"dem: {len(jobs)} tiles to download", flush=True)
    sess = requests.Session(); sess.headers.update(UA)

    def one(j):
        x, y = j
        for k in range(5):
            try:
                r = sess.get(DEM_URL.format(z=DEM_Z, x=x, y=y), timeout=30)
                if r.status_code == 404:
                    return "missing"
                r.raise_for_status()
                p = dem_path(DEM_Z, x, y); p.parent.mkdir(parents=True, exist_ok=True)
                t = p.with_suffix(".part"); t.write_bytes(r.content); t.replace(p)
                return "ok"
            except requests.RequestException:
                time.sleep(1.5 * 2 ** k)
        return "failed"

    with ThreadPoolExecutor(8) as ex:
        res = list(ex.map(one, jobs))
    print("dem:", {k: res.count(k) for k in set(res)}, flush=True)
    if "failed" in res:
        raise SystemExit("some elevation tiles failed; rerun to resume")


def fetch_osm(region, force=False):
    s, w, n, e = region.latlon_bbox(MARGIN)
    ny = max(1, round((n - s) / 0.05)); nx = max(1, round((e - w) / 0.09))
    parts = []
    for j in range(ny):
        for i in range(nx):
            b = (s + (n - s) * j / ny, w + (e - w) * i / nx, s + (n - s) * (j + 1) / ny, w + (e - w) * (i + 1) / nx)
            parts.append((region.cache / f"osm_{i}_{j}.json.gz", ",".join(f"{v:.6f}" for v in b)))

    def one(a):
        path, bb = a
        if path.exists() and not force:
            return
        q = (f'[out:json][timeout:180];(node({bb})[~"."~"."];way({bb});'
             f'relation({bb})[type=multipolygon];relation({bb})[type=restriction];);out geom qt;')
        for k in range(6):
            try:
                r = requests.post(OVERPASS[k % 2], data={"data": q}, headers=UA, timeout=240)
                if r.ok and "remark" not in r.json():
                    path.write_bytes(gzip.compress(r.content, 6))
                    print(f"osm: {path.name} {len(r.content)//1024} KB", flush=True)
                    return
            except (requests.RequestException, ValueError):
                pass
            time.sleep(5 * (k + 1))
        raise RuntimeError(f"overpass failed for {bb}")

    with ThreadPoolExecutor(2) as ex:
        list(ex.map(one, parts))


def load_osm(region):
    seen = {}
    for p in sorted(region.cache.glob("osm_*.json.gz")):
        for el in json.loads(gzip.decompress(p.read_bytes()))["elements"]:
            seen[(el["type"], el["id"])] = el
    return list(seen.values())


if __name__ == "__main__":
    r = Region.load(sys.argv[1])
    print(r.name, r.e0, r.n0, r.e1, r.n1, r.latlon_bbox())
    with ThreadPoolExecutor(2) as ex:
        for f in [ex.submit(fetch_osm, r), ex.submit(fetch_dem, r)]:
            f.result()
