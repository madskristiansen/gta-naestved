"""Builds data/world/npc: what people say, in rural South Zealand Danish, plus one spoken WAV per line (local Piper voice, CC0 data).
Each line is "text on screen" or "text on screen | respelling that makes the voice say it broadly".
Run: tools/voice/env/Scripts/python pipeline/npc_voices.py"""
import json, os, wave, hashlib, sys
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc"); os.makedirs(OUT, exist_ok=True)
T = {
 "hello": ["Goddaw, do! | Goddaw du!", "Nå, goddaw goddaw.", "Hvasså, går'et godt? | Hvasså, går et godt?", "Daw. Do er itte her fra gaden, hva'? | Daw. Du er itte her fra gaden, hva?", "Hør, hva' ka' jæ hjælpe mæ? | Hør, hva ka jæ hjælpe mæ?", "Nå, dér kommer der sørme én å snakker. | Nå, der kommer der sørme en å snakker."],
 "who": ["Jæ hedder Børge. Jæ har boet her i Næstved altid, å jæ flytter itte nu. | Jæ hedder Børge. Jæ har boet her i Næstved altid, å jæ flytter itte nu.", "Mæ? Jæ er bare Kaj. Jæ kommer ude fra Fensmark, dér hvor glasværket lå. | Mæ? Jæ er bare Kaj. Jæ kommer ude fra Fensmark, der hvor glasværket lå.", "Poul Erik. Jæ har kørt mælk i tredive år, så jæ kender hver en grusvej. | Poul Erik. Jæ har kørt mælk i tredive år, så jæ kender hver en grusvej.", "De' rager da itte dæ! Næ, jæ driller bare. Jæ hedder Svend. | De rager da itte dæ! Næ, jæ driller bare. Jæ hedder Svend.", "Verner. Jæ har haft grise ude ve' Herlufmagle, men nu er jæ på pension. | Verner. Jæ har haft grise ude ve Herlufmagle, men nu er jæ på pension.", "Jæ hedder Bent, å jæ er født å opvokset ve' Susåen. | Jæ hedder Bent, å jæ er født å opvokset ve Susåen.", "Jens Ole. De' er mæ der passer hallen, når de spiller håndbold. | Jens Ole. De er mæ der passer hallen, når de spiller håndbold.", "Frede. Å hvem er do så, når do er hjemme? | Frede. Å hvem er du så, når du er hjemme?"],
 "doing": ["Jæ går bare å kigger. Man ska' jo ha' lidt frisk luft. | Jæ går bare å kigger. Man ska jo ha lidt frisk luft.", "Jæ ska' ne' ætter rundstykker, inden de er udsolgt. | Jæ ska ne ætter rundstykker, inden de er udsolgt.", "Ikke en skid, å de' passer mæ skisme godt. | Ikke en skid, å de passer mæ skisme godt.", "Konen har sat mæ te' å klippe hæk, så jæ er lissom gået en tur. | Konen har sat mæ te å klippe hæk, så jæ er lissom gået en tur."],
 "car": ["En Mercedes! Do må da ha' tjent godt på de roer. | En Mercedes! Du må da ha tjent godt på de roer.", "De' er en pæn vogn, men do ka' sgu itte ha' en halmballe i den. | De er en pæn vogn, men du ka sgu itte ha en halmballe i den.", "Diesel? Så ka' den da osse trække noed. | Diesel? Så ka den da osse trække noed.", "Pas nu på den lak, do. Der er grus helt ud te' Karrebæksminde. | Pas nu på den lak du. Der er grus helt ud te Karrebæksminde."],
 "weather": ["Ja, de' blæser, men de' gør de' jo altid her på Sydsjælland. | Ja, de blæser, men de gør de jo altid her på Sydsjælland.", "Vi ku' godt bruge noed regn te' marken. | Vi ku godt bruge noed regn te marken.", "De' bli'r itte bedre, så do ska' bare nyde det. | De blir itte bedre, så du ska bare nyde det."],
 "shop": ["Goddaw goddaw. Hva' sku' det være? | Goddaw goddaw. Hva sku det være?", "Kom do bare indenfor. Kig dæ omkring, det koster itte noed. | Kom du bare indenfor. Kig dæ omkring, det koster itte noed.", "Daw daw! Sig te', hvis do ska' ha' hjælp. | Daw daw! Sig te, hvis du ska ha hjælp.", "Nå, dér kom der sørme en kunde. Det var da dejligt. | Nå, der kom der sørme en kunde. Det var da dejligt."],
 "bye": ["Farvel, do. Å kør nu ordentligt! | Farvel du. Å kør nu ordentligt!", "Nå, vi ses. Hils derhjemme.", "Ja ja. Hav en go' daw. | Ja ja. Hav en go daw."],
 "crash": ["Hva' fanden laver do?! Do ka' da itte bare køre ind i folks stue! | Hva fanden laver du? Du ka da itte bare køre ind i folks stue!", "Næ, nu har jæ aldrig! Se lige den mur! | Næ, nu har jæ aldrig! Se lige den mur!", "Er do helt tosset?! Der bor jo folk derinde! | Er du helt tosset? Der bor jo folk derinde!"],
 "close": ["Hov hov! Se dæ dog for, do! | Hov hov! Se dæ dog for du!", "Sæt da farten ne', din klovn! | Sæt da farten ne, din klovn!", "Do ska' itte køre mæ over! | Du ska itte køre mæ over!"],
}
D = ["nord", "nordøst", "øst", "sydøst", "syd", "sydvest", "vest", "nordvest"]
T["way"] = [f"Axeltorv? De' ligger mod {d}, do. Bare følg vejen, så kommer do der. | Axeltorv? De ligger mod {d} du. Bare følg vejen, så kommer du der." for d in D] + ["Axeltorv? Do står da lige ve' siden a' det! | Axeltorv? Du står da lige ve siden a det!"]
ASK = [["who", "Hvem er du?"], ["doing", "Hvad laver du?"], ["way", "Hvor ligger Axeltorv?"], ["car", "Hvad siger du til min bil?"], ["weather", "Sikke et vejr, hva'?"], ["bye", "Farvel"]]
from piper_tts import PiperVoice, SynthesisConfig
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx")); talk = {}; n = 0; keep = set()
for k, L in T.items():
    talk[k] = []
    for i, s in enumerate(L):
        text, _, say = s.partition(" | "); say = say or text; f = f"{k}_{hashlib.md5(say.encode()).hexdigest()[:8]}.wav"; keep.add(f); p = os.path.join(OUT, f)
        if not os.path.exists(p):
            with wave.open(p, "wb") as w: V.synthesize_wav(say, w, syn_config=SynthesisConfig(length_scale=1.12, noise_scale=.72, noise_w_scale=.95))
        with wave.open(p) as w: n += w.getnframes() / w.getframerate()
        talk[k].append({"t": text, "f": f})
json.dump({"ask": ASK, "say": talk}, open(os.path.join(OUT, "talk.json"), "w", encoding="utf-8"), ensure_ascii=False, indent=1); print(sum(map(len, T.values())), "lines,", round(n), "s of speech")
