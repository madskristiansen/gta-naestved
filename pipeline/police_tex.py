"""Markings of a Danish patrol car (white, neon yellow and dark blue fields, POLITI) and the sign of a station, drawn from scratch
after what can be seen on the cars in the street. Run: .venv/Scripts/python.exe police_tex.py -> assets_src/police/T_*.png"""
import os
from PIL import Image, ImageDraw, ImageFont
O = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets_src", "police"); os.makedirs(O, exist_ok=True); NAVY = (10, 17, 34, 255); NEON = (190, 226, 10, 255); K = 4   # pixels per cm
F = lambda s: ImageFont.truetype("bahnschrift.ttf", s)
def text(d, x, y, s, size, c, a="mm"): d.text((x, y), s, font=F(size), fill=c, anchor=a, stroke_width=max(1, size // 22), stroke_fill=c)
def side(front_right):   # 480 x 100 cm; x runs from the rear bumper to the front, y down from 105 cm over the road
    im = Image.new("RGBA", (480 * K, 100 * K), (255, 255, 255, 0)); d = ImageDraw.Draw(im); X = lambda cm: (cm if front_right else 480 - cm) * K
    def box(a, b, t, u, c): p, q = sorted((X(a), X(b))); d.rectangle([p, t * K, q, u * K], fill=c)
    box(158, 226, 46, 74, NEON); box(268, 330, 46, 74, NAVY); box(428, 478, 40, 62, NEON); box(2, 40, 40, 62, NEON)
    for i in range(52): x = 60 + i * 5.6; box(x, x + 2.2, 30, 30 + (6.5 if not 204 < x < 290 else 0), NAVY) if not 204 < x < 290 else None
    text(d, X(247), 32 * K, "POLITI", 19 * K, NAVY); return im
side(True).save(O + "/T_PolSideR.png"); side(False).save(O + "/T_PolSideL.png")
im = Image.new("RGBA", (140 * K, 40 * K), (255, 255, 255, 0)); text(ImageDraw.Draw(im), 70 * K, 20 * K, "POLITI", 30 * K, NAVY); im.save(O + "/T_PolHood.png")
im = Image.new("RGBA", (1024, 256), (12, 38, 96, 255)); d = ImageDraw.Draw(im); d.rectangle([10, 10, 1013, 245], outline=(240, 240, 240, 255), width=6); text(d, 512, 130, "POLITI", 170, (245, 245, 245, 255)); im.save(O + "/T_PolSign.png")
