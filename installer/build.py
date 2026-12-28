"""Builds build/Installer/Denmark-installer.exe (C#, with the compiler that is part of Windows) and Denmark.exe, the launcher (C++, Visual Studio): python installer/build.py"""
import os, subprocess, sys
from pathlib import Path
from PIL import Image, ImageDraw
H = Path(__file__).resolve().parent; R = H.parent; O = R / "build/Installer"
def build():
    O.mkdir(parents=True, exist_ok=True); s = 256; im = Image.new("RGBA", (s, s)); d = ImageDraw.Draw(im); d.rounded_rectangle((4, 4, 251, 251), 44, fill=(198, 12, 48)); d.rectangle((78, 4, 112, 251), fill="white"); d.rectangle((4, 111, 251, 145), fill="white")
    d.rounded_rectangle((84, 176, 240, 214), 12, fill=(28, 32, 38)); d.polygon([(110, 178), (132, 148), (194, 148), (216, 178)], fill=(28, 32, 38)); d.polygon([(122, 174), (138, 155), (160, 155), (160, 174)], fill=(150, 190, 215)); d.polygon([(168, 174), (168, 155), (190, 155), (204, 174)], fill=(150, 190, 215))
    for x in (118, 206): d.ellipse((x - 19, 195, x + 19, 233), fill=(28, 32, 38), outline=(198, 12, 48), width=4); d.ellipse((x - 7, 207, x + 7, 221), fill=(200, 205, 210))
    im.save(O / "denmark.ico", sizes=[(k, k) for k in (16, 24, 32, 48, 64, 128, 256)]); p = Image.open(R / "data/world/splash.jpg").convert("RGB"); w, h = p.size; k = round(w * 300 / 640); p.crop((0, 60, w, 60 + k)).resize((1280, 600), Image.LANCZOS).save(O / "splash.jpg", quality=86)
    run = lambda c, **k: subprocess.run(c, check=True, cwd=O, **k)
    run([r"C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe", "/nologo", "/utf8output", "/codepage:65001", "/target:winexe", "/platform:anycpu", "/optimize+", "/out:Denmark-installer.exe", "/win32icon:denmark.ico", f"/win32manifest:{H / 'app.manifest'}", "/resource:splash.jpg,splash.jpg", *[f"/r:{x}.dll" for x in ("System", "System.Core", "System.Drawing", "System.Windows.Forms", "System.IO.Compression", "System.IO.Compression.FileSystem", "System.Web.Extensions", "Microsoft.CSharp")], str(H / "Setup.cs")])
    bat = O / "cl.bat"; vs = next(Path(r"C:\Program Files\Microsoft Visual Studio").glob("*/*/VC/Auxiliary/Build/vcvars64.bat"))
    bat.write_text(f'@call "{vs}" >nul\n@rc /nologo /i . /fo launcher.res "{H / "launcher.rc"}" && cl /nologo /O1 /MT /EHsc /DUNICODE /utf-8 "{H / "launcher.cpp"}" launcher.res /Fe:Denmark.exe /link /SUBSYSTEM:WINDOWS user32.lib\n'); run(["cmd", "/c", str(bat)])
    for n in ("Denmark-installer.exe", "Denmark.exe"): print(n, (O / n).stat().st_size // 1024, "kB")
    return O
if __name__ == "__main__": build()
