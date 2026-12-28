"""Spoken lines for people who take a taxi or the bus. Adds taxa_* to data/world/npc/talk.json.
Run after npc_voices.py: tools/voice/env/Scripts/python pipeline/jobs_voices.py"""
import json, os, wave, hashlib
from piper_tts import PiperVoice, SynthesisConfig
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc"); p = os.path.join(OUT, "talk.json"); J = json.load(open(p, encoding="utf-8"))
T = {
 "taxa_in": ["Goddaw. Ka' du køre mig hjem? Jeg har mit eget at skynde mig efter.", "Nå, der var du endelig. Kør du bare.", "Goddaw do. Ikke for stærkt, jeg har lige spist.", "Er det dig, der er taxaen? Nå, det må jo gå."],
 "taxa_ok": ["Det var sørme fint kørt. Farvel do.", "Tak for turen. Den er hjemme.", "Så er vi her. Hav en go' daw."],
 "taxa_bad": ["Aldrig i livet mere. Jeg går næste gang.", "Har du fået kørekort i en cornflakespakke?", "Åh, min ryg. Farvel."],
 "taxa_bump": ["Av for søren!", "Pas nu på, mand!", "Hov hov, der er altså en bagi!"],
}
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx"))
for k, L in T.items():
    J["say"][k] = []
    for s in L:
        f = f"{k}_{hashlib.md5(s.encode()).hexdigest()[:8]}.wav"
        with wave.open(os.path.join(OUT, f), "wb") as w: V.synthesize_wav(s, w, syn_config=SynthesisConfig(length_scale=1.06, noise_scale=.6, noise_w_scale=.85))
        J["say"][k].append({"t": s, "f": f})
json.dump(J, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1); print({k: len(v) for k, v in J["say"].items()})
