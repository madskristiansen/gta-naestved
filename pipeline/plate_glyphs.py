"""Letters for number plates, drawn once from Roboto (Apache 2.0) and packed into a header: python pipeline/plate_glyphs.py <folder with Roboto-Medium.ttf>"""
import sys, zlib, base64
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
CH = "ABCDEFGHIJKLMNOPQRSTUVWXYZ\u00c6\u00d8\u00c50123456789"; CAP = 76; H = 104; BASE = 90; SQ = .82
f = ImageFont.truetype(str(Path(sys.argv[1]) / "Roboto-Medium.ttf"), 100); s = 100 * CAP / -f.getbbox("H", anchor="ls")[1]; f = ImageFont.truetype(str(Path(sys.argv[1]) / "Roboto-Medium.ttf"), round(s))
im = Image.new("L", (4000, H)); x = 0; W = []
for c in CH:
    l, _, r, _ = f.getbbox(c, anchor="ls"); g = Image.new("L", (r - l + 2, H)); ImageDraw.Draw(g).text((1 - l, BASE), c, 255, font=f, anchor="ls"); g = g.resize((round(g.width * SQ), H), Image.LANCZOS); im.paste(g, (x, 0)); W.append(g.width); x += g.width
im = im.crop((0, 0, x, H)); z = zlib.compress(bytes(v & 0xF0 for v in im.tobytes()), 9); b = base64.b64encode(z).decode(); L = [b[i:i + 8000] for i in range(0, len(b), 8000)]
out = Path(__file__).resolve().parents[1] / "game/Denmark/Source/Denmark/DkPlateGlyphs.inl"
out.write_text("// made by pipeline/plate_glyphs.py from Roboto, Copyright Google, Apache License 2.0\nstatic constexpr int32 GW = %d, GH = %d, GBase = %d, GCap = %d;\nstatic const uint8 GWidth[] = { %s };\nstatic const TCHAR* GData[] = {\n%s };\n" % (x, H, BASE, CAP, ", ".join(map(str, W)), ",\n".join('TEXT("%s")' % l for l in L)), "utf-8", newline="\n")
print(x, H, len(z), len(b), dict(zip(CH, W)))
