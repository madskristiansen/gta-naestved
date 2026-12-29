"""Publishes the blocks of the large map (pipeline/dkgeo/atlas.py makes them in data/atlas) as GitHub releases of their own,
"map-1", "map-2"... Only blocks that differ from the published ones are sent, many in one file ("pack"), and the game fetches
just its part of a pack. release/atlas.json says where every block is; the game reads it from the main branch.
  python release/map.py --dry      makes build/Map (packs and the new index) and says what would be sent
  python release/map.py            sends it, waits until GitHub has made the release, and writes release/atlas.json (commit it)
Only for the maintainer. The releases are never marked "latest": that is the game's own."""
import argparse, hashlib, json, os, shutil, subprocess, time, urllib.request
from pathlib import Path

R = Path(__file__).resolve().parents[1]; A = R / "data/atlas"; OUT = R / "build/Map"; REPO = "madskristiansen/gta-naestved"; PACK = 60 << 20; URL = f"https://github.com/{REPO}/releases/download"


def wipe(d):
    if d.exists(): shutil.rmtree(d, onexc=lambda f, p, e: (os.chmod(p, 0o700), f(p)))


def make(url=URL):
    new = json.loads((A / "index.json").read_text("utf-8")); f = R / "release/atlas.json"; old = json.loads(f.read_text("utf-8")) if f.exists() else dict(blocks={}, main=[0, ""])
    tags = {e[2] for e in old["blocks"].values()} | {old["main"][2]} if old["blocks"] else set(); tag = f"map-{max([int(t[4:]) for t in tags] or [0]) + 1}"
    wipe(OUT); (OUT / "packs").mkdir(parents=True); B, n, size, h = {}, 0, 0, None
    for k, e in sorted(new["blocks"].items()):
        o = old["blocks"].get(k)
        if o and o[:2] == e[:2]: B[k] = o; continue
        z, xy = k.split("/"); b = (A / z / f"{xy}.dkb").read_bytes()
        if len(b) != e[0] or hashlib.sha1(b).hexdigest() != e[1]: raise SystemExit(f"{k} is not what the index says: python -m dkgeo.atlas index")
        if h is None or size + len(b) > PACK: n += 1; size = 0; name = f"p{n}.bin"; h = open(OUT / "packs" / name, "wb")
        B[k] = [*e[:2], tag, name, size]; h.write(b); size += len(b)
    if h: h.close()
    m = old["main"] if old["main"][:2] == new["main"][:2] else [*new["main"], tag]
    if m[2] == tag: shutil.copy(A / "main.json.gz", OUT / "packs")
    idx = dict(v=1, block=new["block"], url=url, main=m, blocks=B); (OUT / "atlas.json").write_text(json.dumps(idx, separators=(",", ":")), "utf-8"); F = sorted((OUT / "packs").iterdir())
    print(tag, sum(e[2] == tag for e in B.values()), "of", len(B), "blocks are new,", len(F), "files,", sum(p.stat().st_size for p in F) >> 20, "MB"); return tag, F


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--dry", action="store_true"); ap.add_argument("--url", default=URL); a = ap.parse_args(); tag, F = make(a.url)
    if a.dry or not F: return
    W = OUT / "git"; W.mkdir(); git = lambda *c: subprocess.run(["git", "-C", str(W), *c], check=True); mail = subprocess.run(["git", "-C", str(R), "log", "-1", "--format=%ae"], capture_output=True, text=True).stdout.strip(); name = subprocess.run(["git", "-C", str(R), "log", "-1", "--format=%an"], capture_output=True, text=True).stdout.strip()
    (W / ".github/workflows").mkdir(parents=True); shutil.copy(R / ".github/workflows/map.yml", W / ".github/workflows"); shutil.move(OUT / "packs", W / "packs")
    (W / "sums.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  packs/{p.name}\n" for p in sorted((W / "packs").iterdir())), "utf-8", newline="\n"); (W / ".gitattributes").write_text("* -text\n")
    git("init", "-q", "-b", "up"); git("config", "user.name", name); git("config", "user.email", mail); git("config", "core.compression", "0"); git("add", "-A"); git("commit", "-q", "-m", f"Submit the territory of {tag} for transmission"); git("push", "-q", "-f", f"git@github.com:{REPO}.git", f"up:upload-map/{tag}"); print("sent, waiting for GitHub")
    last = json.loads((OUT / "atlas.json").read_text("utf-8")); want = {e[3] for e in last["blocks"].values() if e[2] == tag} | ({"main.json.gz"} if last["main"][2] == tag else set())
    for _ in range(60):
        try:
            for w in sorted(want):
                with urllib.request.urlopen(urllib.request.Request(f"{URL}/{tag}/{w}", headers={"Range": "bytes=0-0", "User-Agent": "denmark-map"}), timeout=30) as q: q.read(1)
            break
        except Exception: time.sleep(20)
    else: raise SystemExit("the release did not come; look at the actions on GitHub")
    shutil.copy(OUT / "atlas.json", R / "release/atlas.json"); wipe(W); print("published", tag, "- now commit release/atlas.json")


if __name__ == "__main__": main()
