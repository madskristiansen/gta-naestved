"""Puts the blocks of the large map (data/atlas, made by pipeline/dkgeo/atlas.py) into a folder that a web server hands out, each as a file
of its own: <first 12 of its sha1>/<zone>_<x>_<y>.dkb. A changed block gets a new address, so games with an older list keep working.
Blocks of the last published list that are not made here are fetched from where they are now, so that everything has one address.
  python release/host.py --to /srv/map --url http://address --old release/atlas.json --new atlas.json [--from data/atlas]
Commit the new list as release/atlas.json when the address gives out what it says (--check asks for all of them, first byte only).
Only for the maintainer. release/map.py does the same with GitHub releases, for maps small enough for them."""
import argparse, concurrent.futures as cf, hashlib, json, os, urllib.request
from pathlib import Path


def put(p, b):
    if p.exists() and p.stat().st_size == len(b): return 0
    p.parent.mkdir(parents=True, exist_ok=True); t = p.with_suffix(".part"); t.write_bytes(b); os.chmod(t, 0o640); t.replace(p); return len(b)


def get(url, at=0, n=None, tries=3):
    for i in range(tries):
        try:
            with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "denmark-map"} | ({"Range": f"bytes={at}-{at + n - 1}"} if n else {})), timeout=90) as q: return q.read(), q.status
        except Exception:
            if i == tries - 1: raise


def main():
    ap = argparse.ArgumentParser(); [ap.add_argument(f"--{k}", required=k != "from", default="data/atlas" if k == "from" else None) for k in ("to", "url", "old", "new", "from")]; ap.add_argument("--chart", help="work/chart.json of charts.py; else the last list's"); ap.add_argument("--check", action="store_true"); a = ap.parse_args(); a = vars(a)
    A, T = Path(a["from"]), Path(a["to"]); new = json.loads((A / "index.json").read_text("utf-8")); old = json.loads(Path(a["old"]).read_text("utf-8")); B, sent, bad = {}, 0, []; name = lambda k: k.replace("/", "_") + ".dkb"

    def own(k):
        z, xy = k.split("/"); b = (A / z / f"{xy}.dkb").read_bytes(); h = hashlib.sha1(b).hexdigest()
        if [len(b), h] != new["blocks"][k][:2]: return k, None, 0
        return k, [len(b), h, h[:12]], put(T / h[:12] / name(k), b)

    def far(k):
        e = old["blocks"][k]; p = T / e[1][:12] / name(k)
        if p.exists() and p.stat().st_size == e[0]: return k, [*e[:2], e[1][:12]], 0
        b, code = get(f"{old['url']}/{e[2]}/{e[3] if len(e) > 3 else name(k)}", e[4] if len(e) > 4 else 0, e[0]); ok = len(b) == e[0] and hashlib.sha1(b).hexdigest() == e[1]
        return (k, [*e[:2], e[1][:12]], put(p, b)) if ok else (k, None, 0)
    with cf.ThreadPoolExecutor(6) as ex:
        for f, K in ((own, sorted(new["blocks"])), (far, sorted(set(old["blocks"]) - set(new["blocks"])))):
            n = 0
            for k, e, s in ex.map(f, K):
                if e: B[k] = e; sent += s; n += s > 0
                else: bad.append(k)
            print("made here:" if f is own else "from the last list:", len(K), "blocks,", n, "new in the folder", flush=True)
    if bad: raise SystemExit(f"{len(bad)} blocks are not what their list says, for example {bad[:5]}")
    b = (A / "main.json.gz").read_bytes(); h = hashlib.sha1(b).hexdigest(); m = [len(b), h, f"main-{h[:12]}"]; assert m[:2] == new["main"][:2], "main.json.gz is not what the index says"; put(T / m[2] / "main.json.gz", b)
    c = json.loads(Path(a["chart"]).read_text()) if a["chart"] else old.get("chart")   # the pictures of the map (pipeline/dkgeo/charts.py), already in the folder
    if c: assert hashlib.sha1((T / c[2] / "c4_0_0.dkb").read_bytes()).hexdigest() == c[1], "the picture of the whole map is not there"
    Path(a["new"]).write_text(json.dumps(dict(v=1, block=new["block"], url=a["url"], main=m, **(dict(chart=c) if c else {}), **({"signs": old["signs"]} if "signs" in old else {}), blocks=B), separators=(",", ":")), "utf-8"); print(len(B), "blocks,", sum(e[0] for e in B.values()) >> 20, "MB, of which", sent >> 20, "MB new")
    if a["check"]:
        def ask(u):
            try: return get(u, 0, 1)[1] == 206
            except Exception: return False
        with cf.ThreadPoolExecutor(6) as ex: r = list(ex.map(ask, [f"{a['url']}/{e[2]}/{name(k)}" for k, e in B.items()] + [f"{a['url']}/{m[2]}/main.json.gz"]))
        print(sum(r), "of", len(r), "answer at the address")


if __name__ == "__main__": main()
