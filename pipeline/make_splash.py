"""Builds the start-up picture (Content/Splash/Splash.bmp) from an in-game screenshot."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

game = Path(__file__).resolve().parent.parent / "game" / "Denmark"
src = Path(sys.argv[1]) if len(sys.argv) > 1 else game / "Saved/DkTest/key_brake_S.png"
W, H = 1120, 507
im = Image.open(src).convert("RGB").crop((0, 0, 1280, 580)).resize((W, H), Image.LANCZOS)
shade = Image.new("L", (1, H))
for y in range(H):
    shade.putpixel((0, y), int(225 * min(1, max(0, (y - H * .5) / (H * .4)))))
im.paste((14, 17, 21), (0, 0, W, H), shade.resize((W, H)))
d = ImageDraw.Draw(im)
f = lambda n, s: ImageFont.truetype(f"C:/Windows/Fonts/{n}.ttf", s)
d.text((40, H - 128), "DENMARK", font=f("segoeuib", 54), fill=(242, 242, 238))
d.text((43, H - 58), "Indlæser Næstved … det tager op til et minut", font=f("segoeui", 22), fill=(190, 198, 205))
out = game / "Content/Splash/Splash.bmp"
im.save(out)
im.save(sys.argv[2]) if len(sys.argv) > 2 else None
