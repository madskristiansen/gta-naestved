"""Publishes the blocks of the large map (pipeline/dkgeo/atlas.py makes them in data/atlas) as GitHub releases of their own,
"map-1", "map-2"... Only blocks that differ from the published ones are sent, many in one file ("pack"), and the game fetches
just its part of a pack. release/atlas.json says where every block is; the game reads it from the main branch.
  python release/map.py --dry      makes build/Map (packs and the new index) and says what would be sent
  python release/map.py            sends it, waits until GitHub has made the release, and writes release/atlas.json (commit it)
Only for the maintainer. The releases are never marked "latest": that is the game's own."""
import argparse, hashlib, json, os, shutil, subprocess, time, urllib.request
from pathlib import Path

R = Path(__file__).resolve().parents[1]; A = R / "data/atlas"; OUT = R / "build/Map"; REPO = "madskristiansen/gta-naestved"; PACK = 60 << 20; SEND = 1500 << 20; URL = f"https://github.com/{REPO}/releases/download"   # GitHub takes 2 GB in one go: a large map becomes several releases


def wipe(d):
    if d.exists(): shutil.rmtree(d, onexc=lambda f, p, e: (os.chmod(p, 0o700), f(p)))


def make(url=URL, send=SEND):
    new = json.loads((A / "index.json").read_text("utf-8")); f = R / "release/atlas.json"; old = json.loads(f.read_text("utf-8")) if f.exists() else dict(blocks={}, main=[0, ""])
    tags = {e[2] for e in old["blocks"].values()} | {old["main"][2]} if old["blocks"] else set(); num = max([int(t[4:]) for t in tags] or [0]) + 1; tag = f"map-{num}"
    wipe(OUT); (OUT / "packs" / tag).mkdir(parents=True); B, n, size, h, sent = {}, 0, 0, None, 0
    for k, e in sorted(new["blocks"].items()):
        o = old["blocks"].get(k)
        if o and o[:2] == e[:2]: B[k] = o; continue
        z, xy = k.split("/"); b = (A / z / f"{xy}.dkb").read_bytes()
        if len(b) != e[0] or hashlib.sha1(b).hexdigest() != e[1]: raise SystemExit(f"{k} is not what the index says: python -m dkgeo.atlas index")
        if h is None or size + len(b) > PACK:
            if h: h.close()
            if sent + PACK > send: num += 1; tag = f"map-{num}"; (OUT / "packs" / tag).mkdir(); n = sent = 0
            n += 1; size = 0; name = f"p{n}.bin"; h = open(OUT / "packs" / tag / name, "wb")
        B[k] = [*e[:2], tag, name, size]; h.write(b); size += len(b); sent += len(b)
    if h: h.close()
    m = old["main"] if old["main"][:2] == new["main"][:2] else [*new["main"], tag]
    if m[2] == tag: shutil.copy(A / "main.json.gz", OUT / "packs" / tag)
    idx = dict(v=1, block=new["block"], url=url, main=m, blocks=B); (OUT / "atlas.json").write_text(json.dumps(idx, separators=(",", ":")), "utf-8"); F = {d.name: sorted(d.iterdir()) for d in sorted((OUT / "packs").iterdir(), key=lambda d: int(d.name[4:])) if any(d.iterdir())}
    for t, f in F.items(): print(t, sum(e[2] == t for e in B.values()), "of", len(B), "blocks,", len(f), "files,", sum(p.stat().st_size for p in f) >> 20, "MB")
    return F


def push(tag, files):
    """One release: its packs go up on a branch, and GitHub's own machine makes the release of it."""
    W = OUT / "git"; wipe(W); (W / "packs").mkdir(parents=True); git = lambda *c: subprocess.run(["git", "-C", str(W), *c], check=True); who = lambda f: subprocess.run(["git", "-C", str(R), "log", "-1", f"--format={f}"], capture_output=True, text=True).stdout.strip()
    (W / ".github/workflows").mkdir(parents=True); shutil.copy(R / ".github/workflows/map.yml", W / ".github/workflows"); want = [p.name for p in files]
    for p in files: shutil.move(p, W / "packs" / p.name)
    (W / "sums.txt").write_text("".join(f"{hashlib.sha256((W / 'packs' / n).read_bytes()).hexdigest()}  packs/{n}\n" for n in want), "utf-8", newline="\n"); (W / ".gitattributes").write_text("* -text\n")
    git("init", "-q", "-b", "up"); git("config", "user.name", who("%an")); git("config", "user.email", who("%ae")); git("config", "core.compression", "0"); git("add", "-A"); git("commit", "-q", "-m", f"Submit the territory of {tag} for transmission"); git("push", "-q", "-f", f"git@github.com:{REPO}.git", f"up:upload-map/{tag}"); print("sent", tag, "- waiting for GitHub", flush=True); wipe(W)
    for _ in range(60):
        try:
            for w in want:
                with urllib.request.urlopen(urllib.request.Request(f"{URL}/{tag}/{w}", headers={"Range": "bytes=0-0", "User-Agent": "denmark-map"}), timeout=30) as q: q.read(1)
            return
        except Exception: time.sleep(20)
    raise SystemExit(f"{tag} did not come; look at the actions on GitHub")


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--dry", action="store_true"); ap.add_argument("--url", default=URL); ap.add_argument("--send", type=int, default=SEND >> 20, help="MB in one release"); a = ap.parse_args(); F = make(a.url, a.send << 20)
    if a.dry or not F: return
    for tag, files in F.items(): push(tag, files)
    shutil.copy(OUT / "atlas.json", R / "release/atlas.json"); print("published", ", ".join(F), "- now commit release/atlas.json")


if __name__ == "__main__": main()
