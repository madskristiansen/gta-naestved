"""Download raw geodata (cached): OSM via Overpass, DHM/Terraen LiDAR terrain via Mapterhorn."""
import gzip, json, math, os, pickle, sys, threading, time
from concurrent.futures import ThreadPoolExecutor
import requests, urllib3
from .region import Region, CACHE

os.environ.setdefault("RES_OPTIONS", "timeout:1 attempts:2")  # a dead name server costs one second and not five
urllib3.util.connection.HAS_IPV6 = False  # where a machine has a dead way out by IPv6 every new connection cost 40 s
UA = {"User-Agent": "geo-tile-pipeline/0.1"}
OVERPASS = ["https://overpass-api.de/api/interpreter", "https://overpass.kumi.systems/api/interpreter"]
DEM_URL = "https://tiles.mapterhorn.com/{z}/{x}/{y}.webp"
DEM_Z = 16  # 512 px tiles -> ~0.68 m/px at 55N
MARGIN = 60


SESS = requests.Session(); SESS.headers.update(UA)


def merc_px(lon, lat, z=DEM_Z, size=512):
    n = 2 ** z * size
    return (lon + 180) / 360 * n, (1 - math.asinh(math.tan(math.radians(lat))) / math.pi) / 2 * n


def dem_path(z, x, y):
    return CACHE / "dem" / str(z) / str(x) / f"{y}.webp"


def dem_file(z, x, y, up=6):
    """The elevation tile that covers this one: itself or a coarser one, with how many levels coarser."""
    for k in range(up + 1):
        p = dem_path(z - k, x >> k, y >> k)
        if p.exists(): return p, k
    return None, 0


def fetch_dem(region):
    DEM_Z = region.dem_z
    s, w, n, e = region.latlon_bbox(MARGIN)
    x0, y0 = merc_px(w, n, DEM_Z); x1, y1 = merc_px(e, s, DEM_Z)
    jobs = [(x, y) for x in range(int(x0 // 512), int(x1 // 512) + 1)
            for y in range(int(y0 // 512), int(y1 // 512) + 1)
            if dem_file(DEM_Z, x, y)[0] is None]
    print(f"dem: {len(jobs)} tiles to download", flush=True)
    sess = SESS   # one for all calls: atlas.py asks for a single tile at a time, for every tunnel

    def one(j, z=DEM_Z):
        x, y = j; p = dem_path(z, x, y)
        if p.exists(): return "ok"
        for k in range(5):
            try:
                r = sess.get(DEM_URL.format(z=z, x=x, y=y), timeout=30)
                if r.status_code == 404: return one((x >> 1, y >> 1), z - 1) if z > DEM_Z - 6 else "missing"
                r.raise_for_status(); p.parent.mkdir(parents=True, exist_ok=True)
                t = p.with_suffix(f".{threading.get_ident()}"); t.write_bytes(r.content); t.replace(p); return "ok"
            except (requests.RequestException, OSError):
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
    if (region.cache / "osm.pkl").exists(): return pickle.loads((region.cache / "osm.pkl").read_bytes())   # cut from a country file by atlas.py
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
