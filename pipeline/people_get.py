"""Downloads the chosen Microsoft Rocketbox people and movements (MIT licence) and shrinks their textures."""
import json, os, sys, io, urllib.request, urllib.parse
from concurrent.futures import ThreadPoolExecutor as TP
from PIL import Image
R = "https://raw.githubusercontent.com/microsoft/Microsoft-Rocketbox/master/"; OUT = sys.argv[1]; T = [x["path"] for x in json.load(open(sys.argv[2]))["tree"]]
WHO = ["02", "03", "05", "08", "12", "13", "14"]; AN = "Assets/Animations/all_animations_max_motextr_"
ANIM = {"idle": "static/m_idle_neutral_02", "idle2": "static/m_idle_look_around_03", "talk1": "static/m_gestic_talk_neutral_01", "talk2": "static/m_gestic_talk_relaxed_02", "angry": "xyz/m_gestic_talk_angry_01", "listen": "static/m_gestic_listen_neutral_02", "crouch": "static/m_crouch_idle", "walk": "xy/m_walk_neutral_01", "run": next(p for p in T if "motextr_xy/m_run_neutral" in p or "motextr_xy/m_jog" in p)[len(AN):-8]}
def raw(p): return urllib.request.urlopen(urllib.request.Request(R + urllib.parse.quote(p), None, {"User-Agent": "geo-tile-pipeline/0.1"}), timeout=60).read()
J = [(AN + v + ".max.fbx", "anim/" + k + ".fbx") for k, v in ANIM.items()]
for w in WHO:
    for p in T:
        if p.startswith(f"Assets/Avatars/Adults/Male_Adult_{w}/"):
            b = os.path.basename(p)
            if b.endswith("_facial.fbx"): J.append((p, f"p{w}/person.fbx"))
            elif b.endswith(".tga") and "specular" not in b: J.append((p, f"p{w}/" + ("body" if "_body_" in b else "head" if "_head_" in b else "opacity") + ("_N" if "normal" in b else "_C") + ".png"))
def go(j):
    f = os.path.join(OUT, j[1]); os.makedirs(os.path.dirname(f), exist_ok=True)
    if os.path.exists(f): return 0
    d = raw(j[0])
    if f.endswith(".png"): im = Image.open(io.BytesIO(d)); im.load(); n = 1024 if "opacity" in f else 2048; im.resize((n, n), Image.LANCZOS).save(f) if im.width > n else im.save(f)
    else: open(f, "wb").write(d)
    return len(d)
print(ANIM["run"], len(J), "files", sum(TP(6).map(go, J)) // 2**20, "MB downloaded")
