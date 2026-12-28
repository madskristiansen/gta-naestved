"""Puts the title on the start-up picture: Content/Splash/Splash.bmp (while the program starts) and data/world/splash.jpg (while the town loads).
python pipeline/make_splash.py [picture]"""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
root = Path(__file__).resolve().parent.parent; im = Image.open(sys.argv[1] if len(sys.argv) > 1 else root / "assets_src/splash/splash.png").convert("RGB")
def title(w, h):
    k = max(w / im.width, h / im.height); p = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS); x, y = (p.width - w) // 2, (p.height - h) // 2; p = p.crop((x, y, x + w, y + h)); d = ImageDraw.Draw(p, "RGBA"); f = lambda n, s: ImageFont.truetype(f"C:/Windows/Fonts/{n}.ttf", round(s * h))
    for o, c in ((.004, (0, 0, 0, 130)), (0, (246, 243, 234, 255))): d.text((w * .042 + o * h, h * .06 + o * h), "DENMARK", font=f("seguibl", .125), fill=c); d.text((w * .046 + o * h, h * .215 + o * h), "NÆSTVED OG OMEGN", font=f("segoeuib", .032), fill=c if o else (255, 176, 84, 255))
    return p
title(1120, 630).save(root / "game/Denmark/Content/Splash/Splash.bmp"); title(2560, 1440).save(root / "data/world/splash.jpg", quality=88)
