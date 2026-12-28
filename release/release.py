"""Publishes the build in build/Windows as a new version: python release/release.py "what is new" [--dry]
Only parts that changed since the last release are uploaded. The game reads version.json from the latest release and offers the update."""
import hashlib, json, os, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path
import delta
R = Path(__file__).resolve().parent.parent; W = R / "build/Windows"; REPO = "madskristiansen/gta-naestved"; SSH = f"git@github.com:{REPO}.git"; notes = sys.argv[1]; dry = "--dry" in sys.argv
if subprocess.run([sys.executable, str(R / "server/check_sync.py")]).returncode: sys.exit("game and server are out of step: not published")
sys.stdout.reconfigure(encoding="utf-8"); U = R / "build/Upload"; last_f = R / "release/latest.json"; last = json.loads(last_f.read_text("utf-8")) if last_f.exists() else dict(build=0, parts=[])
def under(d, to, skip=()): return [(f"{to}/{p.relative_to(d).as_posix()}", p) for p in sorted(d.rglob("*")) if p.is_file() and p.suffix not in skip]
def wipe(d):
    if d.exists(): shutil.rmtree(d, onexc=lambda f, p, e: (os.chmod(p, 0o700), f(p)))
man = json.loads((R / "data/world/manifest.json").read_text("utf-8"))
for r in man["regions"].values(): r["spawn"] = dict(address="Axeltorv, 4700 Næstved", e=675406.4, n=6123925.6)   # never the player's own start place
tmp = Path(tempfile.mkdtemp()); (tmp / "manifest.json").write_text(json.dumps(man, indent=1), "utf-8")
exe = tmp / "Denmark.exe"; b = (W / "Denmark/Binaries/Win64/Denmark.exe").read_bytes(); me = Path.home().name   # the compiler leaves the builder's own folder names in the program: same length, other letters
for k in ("utf-8", "utf-16-le"):
    for sep in ("\\", "/"): b = b.replace(f"Users{sep}{me}{sep}".encode(k), f"Users{sep}{'x' * len(me)}{sep}".encode(k))
exe.write_bytes(b)
sys.path.insert(0, str(R / "installer")); import build as installer; I = installer.build()
E = Path.home() / "Epic Games/UE_5.9/Engine/Binaries/ThirdParty/AppLocalDependencies/Win64/x64/Microsoft.VC.CRT"; crt = [(f"Denmark/Binaries/Win64/{p.name}", p) for p in sorted(E.glob("*.dll"))]; assert len(crt) > 5   # the runtime the game needs and a fresh Windows lacks
parts = {
    "game.zip": [("Denmark.exe", I / "Denmark.exe"), ("Update.ps1", R / "release/Update.ps1"), ("LAES MIG.txt", R / "release/LAES MIG.txt"), ("LICENSES.md", R / "docs/SOURCES.md"), ("NOTICES.txt", W / "NOTICES.txt")] + under(W / "Denmark/Binaries", "Denmark/Binaries", (".pdb",)) + crt,
    "engine.zip": under(W / "Engine", "Engine", (".pdb",)), "content.zip": under(W / "Denmark/Content", "Denmark/Content"),
    "map.zip": [("data/world/manifest.json", tmp / "manifest.json")] + [x for x in under(R / "data/world", "data/world", (".part",)) if not x[0].endswith("/manifest.json")]}
parts["game.zip"] = [(a, exe if a == "Denmark/Binaries/Win64/Denmark.exe" else p) for a, p in parts["game.zip"]]
own = R / "release/private.txt"   # one private phrase per line; this file is not in git
private = [s.encode(k) for s in own.read_text("utf-8").split("\n") if s.strip() for k in ("utf-8", "utf-16-le")]
for n, L in parts.items():
    for a, p in L:
        if p.suffix in (".exe", ".ps1", ".txt", ".md", ".json", ".ini") and any(x in p.read_bytes() for x in private): sys.exit(f"private text in {a}: not published")
KEEP = R / "build/Releases"; KEEP.mkdir(parents=True, exist_ok=True); EXE = "Denmark/Binaries/Win64/Denmark.exe"; patches, trees = [], {}   # what earlier releases looked like, to make small updates from
build = last["build"] + 1; old = {p["name"]: p for p in last["parts"]}; wipe(U); (U / "chunks").mkdir(parents=True); out = []
for n, L in parts.items():
    h = hashlib.sha256()
    for a, p in L: h.update(a.encode()); h.update(hashlib.sha256(p.read_bytes()).digest())
    tree = trees[n] = h.hexdigest()
    if n in old and old[n]["tree"] == tree: out.append(old[n]); patches += [q for q in last.get("patches", []) if q["name"] == n]; print(n, "unchanged"); continue
    z = tmp / n
    with zipfile.ZipFile(z, "w") as f:
        for a, p in L: f.write(p, a, zipfile.ZIP_STORED if p.suffix in (".ucas", ".dkt", ".gz") else zipfile.ZIP_DEFLATED, 6)
    s = hashlib.sha256()
    with z.open("rb") as f:
        i = 0
        while b := f.read(90 << 20): s.update(b); (U / "chunks" / f"{n}.{i:03}").write_bytes(b); i += 1
    out.append(dict(name=n, tree=tree, sha256=s.hexdigest(), size=z.stat().st_size, url=f"https://github.com/{REPO}/releases/download/v{build}/{n}")); print(n, f"{z.stat().st_size / 1e6:.0f} MB in {i} pieces"); full = z.stat().st_size; z.unlink()
    for ix in sorted(KEEP.glob(f"{n}-*.npz"), key=lambda q: -q.stat().st_mtime)[:3]:
        was = ix.stem.split("-")[-1]; f = tmp / f"{n[:-4]}-from-{was[:10]}.dkp"; e = KEEP / f"{was}.exe"
        if was == tree: continue
        F = delta.make(ix, L, f, e if n == "game.zip" and e.exists() else None); size = f.stat().st_size
        if size < full * .7:
            b = f.read_bytes(); patches.append(dict(name=n, **{"from": was}, file=f.name, url=f"https://github.com/{REPO}/releases/download/v{build}/{f.name}", size=size, sha256=hashlib.sha256(b).hexdigest(), files=F))
            for i in range(0, len(b), 90 << 20): (U / "chunks" / f"{f.name}.{i // (90 << 20):03}").write_bytes(b[i:i + (90 << 20)])
        print("  update from", was[:10], f"{size / 1e6:.1f} MB")
for n, L in parts.items():   # remember this one
    ix = KEEP / f"{n}-{trees[n]}.npz"
    if ix.exists(): os.utime(ix)
    else: delta.index(L, ix)
    if n == "game.zip": (KEEP / f"{trees[n]}.exe").write_bytes(exe.read_bytes())
    for q in sorted(KEEP.glob(f"{n}-*.npz"), key=lambda q: -q.stat().st_mtime)[3:]: q.unlink(); (KEEP / f"{q.stem.split('-')[-1]}.exe").unlink(missing_ok=True)
shutil.rmtree(tmp); txt = json.dumps(dict(build=build, version=f"0.{build}", notes=notes, server=(R / "release/server.txt").read_text("utf-8").strip(), parts=out, patches=patches), ensure_ascii=False, indent=1)
shutil.copy(I / "Denmark-installer.exe", U); (U / "version.json").write_text(txt, "utf-8", newline="\n"); (U / "notes.md").write_text(notes + "\n\nNy spiller: hent og start **Denmark-installer.exe**. Windows advarer måske, fordi den ikke er signeret: vælg Flere oplysninger og Kør alligevel. Uden installer: hent Denmark-full.zip, pak den ud i en mappe, og start Denmark.exe. De andre filer bruger spillet selv til opdateringer.\n", "utf-8")
if not any((U / "chunks").iterdir()): sys.exit("nothing changed")
if dry: print("dry run:", U); sys.exit()
shutil.copytree(R / ".github", U / ".github"); g = lambda *a: subprocess.run(["git", "-C", str(U), *a], check=True)
g("init", "-q", "-b", f"upload/{build}")
for k, v in {"user.name": "madskristiansen", "user.email": "madskristiansen@users.noreply.github.com", "core.autocrlf": "false", "core.compression": "0"}.items(): g("config", k, v)
g("add", "-A"); g("commit", "-q", "-m", f"Transitory conveyance of the segmented binary corpus constituting build {build}, pending its algorithmic reunification"); g("push", "-q", SSH, f"upload/{build}")
last_f.write_text(txt, "utf-8", newline="\n"); (W / "version.json").write_text(txt, "utf-8", newline="\n"); wipe(U); print("uploaded build", build)
