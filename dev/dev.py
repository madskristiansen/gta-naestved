"""One tool for everybody who works on the game, people and agents. Needs only Python 3.10 or newer.

  python dev/dev.py doctor               what this machine has, and what it can therefore do
  python dev/dev.py get                  fetch the newest published game into build/Windows (about 850 MB): models, sounds and map come with it
  python dev/dev.py build                compile game/Denmark/Source and put the program into build/Windows (Windows, Unreal 5.9)
  python dev/dev.py shot "NAME:E,N,HEIGHT,DIRECTION,TILT[,HOUR]" [seconds] [-DkFlag ...]   pictures from the game, in build/shots
  python dev/dev.py run [seconds] [-DkFlag ...]    run the game by itself and show what it logs
  python dev/dev.py test                 everything that can be checked without Unreal; the same as on GitHub

UE_ROOT: Unreal's folder, if it is not found. DK_GAME: another folder than build/Windows."""
import ast, hashlib, json, os, shutil, subprocess, sys, time, urllib.request, zipfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent; W = Path(os.environ.get("DK_GAME", R / "build/Windows")).resolve(); EXE = W / "Denmark/Binaries/Win64/Denmark.exe"; SAVED = W / "Denmark/Saved"
LATEST = "https://github.com/madskristiansen/gta-naestved/releases/latest/download/version.json"
def engine():
    for p in (os.environ.get("UE_ROOT"), Path.home() / "Epic Games/UE_5.9", r"C:\Program Files\Epic Games\UE_5.9"):
        if p and (Path(p) / "Engine/Build/BatchFiles/Build.bat").exists(): return Path(p)
def fetch(url, f=None, sha=None):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "denmark-dev"}), timeout=60) as r:
        if not f: return r.read()
        h = hashlib.sha256()
        with f.open("wb") as o:
            while b := r.read(1 << 20): h.update(b); o.write(b)
    if h.hexdigest() != sha: f.unlink(); sys.exit(f"{url}: damaged on the way, try again")
def doctor():
    win = os.name == "nt"; ue = engine(); game = EXE.exists(); print("Python", sys.version.split()[0]); print("Unreal 5.9:", ue or "not found (set UE_ROOT)"); print("game in", W, "-", "yes" if game else "no, run: get")
    print("can do here: test, server/, docs/" + (", pictures" if win and game else "") + (", compile" if win and ue else "") + ("" if win else "   (the game itself needs Windows)"))
def get():
    if W.exists() and any(W.iterdir()): sys.exit(f"{W} is already there. Move it away first to fetch the game again.")
    if shutil.disk_usage(R).free < 4e9: sys.exit("needs 4 GB of free disk")
    v = json.loads(fetch(LATEST)); t = W.with_name(W.name + ".part"); shutil.rmtree(t, ignore_errors=True); t.mkdir(parents=True)
    for p in v["parts"]:
        print(p["name"], p["size"] // 1000000, "MB", flush=True); z = t / p["name"]; fetch(p["url"], z, p["sha256"])
        with zipfile.ZipFile(z) as f: f.extractall(t)
        z.unlink()
    if W.exists(): W.rmdir()
    t.rename(W); print("version", v["version"], "in", W)
def build():
    ue = engine() or sys.exit("Unreal 5.9 not found: install it, or set UE_ROOT"); env = dict(os.environ); own = R / "tools/sdks"
    if own.exists(): env.setdefault("UE_SDKS_ROOT", str(own))
    if not EXE.exists(): sys.exit("no game to put the program into, run first: get")
    log = R / "build/compile.log"; log.parent.mkdir(exist_ok=True)
    with log.open("wb") as o: c = subprocess.run([str(ue / "Engine/Build/BatchFiles/Build.bat"), "Denmark", "Win64", "Development", f"-Project={R / 'game/Denmark/Denmark.uproject'}", "-WaitMutex", "-MaxParallelActions=4"], env=env, stdout=o, stderr=subprocess.STDOUT).returncode
    if c: L = log.read_text("utf-8", "replace").splitlines(); print("\n".join(dict.fromkeys(x[:300] for x in L if "error" in x.lower())) or "\n".join(L[-20:])); sys.exit(f"did not compile, all of it in {log}")
    shutil.copy2(R / "game/Denmark/Binaries/Win64/Denmark.exe", EXE); print("compiled and in place:", EXE)
def run(a, shots=None):
    if not EXE.exists(): sys.exit("no game here, run first: get")
    sec = int(a.pop(0)) if a and a[0].isdigit() else 90; log = SAVED / "dev.log"; pics = SAVED / "DkTest"; shutil.rmtree(pics, ignore_errors=True)
    # -unattended: no update offer, no joining of the public world, no settings saved
    p = subprocess.Popen([str(EXE), "-windowed", "-ResX=1280", "-ResY=720", "-unattended", "-RenderOffscreen", f"-abslog={log}", *([f"-DkShots={shots}"] if shots else []), *a])
    try: print("exit", p.wait(sec))
    except subprocess.TimeoutExpired: p.kill(); p.wait(); print(f"stopped after {sec} s")
    for x in log.read_text("utf-8", "replace").splitlines() if log.exists() else []:
        if " DK " in x or "DK shot" in x or "Fatal" in x or "Assertion" in x: print(x.split("Display: ")[-1][:260])
    if pics.exists():
        to = R / "build/shots"; to.mkdir(parents=True, exist_ok=True)
        for f in sorted(pics.glob("*.png")): shutil.copy2(f, to / f.name); print("picture:", to / f.name)
def test():
    bad = []; files = subprocess.run(["git", "ls-files", "-co", "--exclude-standard"], cwd=R, capture_output=True, text=True, encoding="utf-8", check=True).stdout.splitlines()
    for n in files:
        p = R / n
        if not p.is_file(): continue
        most = 6 if n == "release/atlas.json" else 1.5  # the list of the blocks of the map grows with every country; past 6 MB it has to be divided
        if p.stat().st_size > most * 1e6: bad.append(f"{n}: over {most} MB, too big for this repository")
        if p.suffix.lower() in (".uasset", ".umap", ".pak", ".exe", ".dll", ".glb", ".gltf", ".fbx", ".blend", ".wav", ".zip"): bad.append(f"{n}: models, sounds and programs do not belong here, see AGENTS.md")
        if p.suffix == ".py":
            try: ast.parse(p.read_text("utf-8"), n)
            except SyntaxError as e: bad.append(f"{n}: {e}")
    print("files", "ok" if not bad else "\n  ".join(["FAIL", *bad]), flush=True); c = subprocess.run([sys.executable, "-X", "utf8", "test_server.py"], cwd=R / "server").returncode
    sys.exit("FAIL" if bad or c else print("all ok"))
if __name__ == "__main__":
    a = sys.argv[1:]; do = a.pop(0) if a else ""
    if do == "run": run(a)
    elif do == "shot" and a: run(a[1:], a[0])
    elif do in ("doctor", "get", "build", "test"): globals()[do]()
    else: print(__doc__)
