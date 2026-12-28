"""Pictures for the council's road crew: orange vest with reflective bands, lettering on the truck. Drawn from scratch.
Run: .venv/Scripts/python.exe works_tex.py -> assets_src/works/T_*.png"""
import os
from PIL import Image, ImageDraw, ImageFont
O = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "assets_src", "works"); os.makedirs(O, exist_ok=True)
F = lambda s: ImageFont.truetype("bahnschrift.ttf", s)
# the vest: the picture runs upwards from the hip (left) to the shoulder (right)
im = Image.new("RGBA", (256, 128), (255, 84, 8, 255)); d = ImageDraw.Draw(im)
for x in (62, 128): d.rectangle([x - 4, 0, x + 26, 127], fill=(222, 232, 30, 255)); d.rectangle([x, 0, x + 22, 127], fill=(214, 218, 220, 255))
im.save(O + "/T_WorkVest.png")
im = Image.new("RGBA", (1024, 256), (255, 255, 255, 0)); d = ImageDraw.Draw(im); d.rectangle([0, 196, 1023, 232], fill=(236, 238, 236, 255)); d.text((512, 100), "KOMMUNEN", font=F(150), fill=(245, 245, 245, 255), anchor="mm", stroke_width=5, stroke_fill=(245, 245, 245, 255)); im.save(O + "/T_WorkSide.png")
