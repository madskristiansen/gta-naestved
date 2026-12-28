"""Compares the packets of the game (DkNet.cpp, DkNet.h) with those of the server, and refuses a changed packet with an unchanged version. Run by test_server.py and before every release.
python check_sync.py [--accept]     --accept: remember the present form, after PROTO went up on both sides"""
import hashlib, json, re, sys
from pathlib import Path
import denmark_server as D
H = Path(__file__).resolve().parent; SRC = H.parent / "game/Denmark/Source/Denmark"; LOCK = H / "protocol.json"
def form():
    c, h, g = ((SRC / n).read_text("utf8") for n in ("DkNet.cpp", "DkNet.h", "DkGirl.h")); s = lambda t, p: re.search(p, t, re.S).group(1)
    names = [x.split("=")[0].strip()[2:] for x in s(c, r"enum : uint8 \{(.*?)\};").split(",")]; sizes = {k: int(v) for k, v in re.findall(r"sizeof\((F\w+)\) == (\d+)", s(c, r"static_assert\((sizeof\(FHead\).*?), \""))}
    strip = lambda t: re.sub(r"\s+", " ", re.sub(r"/\*.*?\*/|//[^\n]*", "", t, flags=re.S)).strip(); body = [strip(s(h, r"struct %s (\{.*?\});" % n)) for n in ("FDkState", "FDkHit", "FDkAir")] + [strip(s(g, r"struct FDkLook\s*\{\s*(uint8 .*?;)"))]
    return dict(proto=int(s(c, r"PROTO = (\d+)")), magic=int(s(c, r"MAGIC = (0x\w+)"), 16), names=names, sizes=sizes, form=hashlib.sha256(json.dumps([names, sizes, body]).encode()).hexdigest()[:16])
def problems():
    if not SRC.exists(): return []   # the server alone, without the game's source
    f = form(); p = []; want = dict(FHead=D.HEAD.size, FDkState=D.ST.size, FDkHit=D.HT.size, FThing=D.CR.size)
    if f["proto"] != D.PROTO: p.append(f"version {f['proto']} in the game, {D.PROTO} in the server")
    if f["magic"] != D.MAGIC: p.append("MAGIC differs")
    p += [f"{k}: {f['sizes'].get(k)} bytes in the game, {v} in the server" for k, v in want.items() if f["sizes"].get(k) != v] + [f"packet {n} is number {i} in the game, {getattr(D, n, None)} in the server" for i, n in enumerate(f["names"], 1) if getattr(D, n, None) != i]
    old = json.loads(LOCK.read_text()) if LOCK.exists() else {}
    if old and old["form"] != f["form"]: p.append("the packets changed: raise PROTO in both, then run check_sync.py --accept" if old["proto"] == f["proto"] else "new version: run check_sync.py --accept")
    return p
if __name__ == "__main__":
    if "--accept" in sys.argv:
        f = form(); old = json.loads(LOCK.read_text()) if LOCK.exists() else {}
        if old and old["form"] != f["form"] and old["proto"] >= f["proto"]: sys.exit("raise PROTO first")
        LOCK.write_text(json.dumps(dict(proto=f["proto"], form=f["form"])) + "\n")
    p = problems(); print("\n".join(p) or f"in step, version {D.PROTO}"); sys.exit(bool(p))
