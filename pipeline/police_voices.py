"""Spoken lines for the police, in the same local Danish voice as the townspeople, a little calmer. Adds cop_* to data/world/npc/talk.json.
Run after npc_voices.py: tools/voice/env/Scripts/python pipeline/police_voices.py"""
import json, os, wave, hashlib
from piper_tts import PiperVoice, SynthesisConfig
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc"); p = os.path.join(OUT, "talk.json"); J = json.load(open(p, encoding="utf-8"))
T = {
 "cop_stop": ["Goddaw. Ka' du sige mig, hvor stærkt du kørte der?", "Så, så. Sluk lige motoren. Kørekort og papirer, tak.", "Nå da da. Det gik vist lidt stærkt, hva'?"],
 "cop_arrest": ["Så er det nok. Du er anholdt. Du kommer med på stationen.", "Ud af bilen. Du skal med ind på Parkvej."],
 "cop_halt": ["Stop! Det er politiet!", "Hov! Bliv stående, du der!", "Stå stille! Politiet!"],
 "cop_run": ["Kom så her, din bandit!", "Det nytter ikke noget, vi ka' jo se dig!", "Stop så, for søren da!", "Ka' du så komme tilbage!"],
 "cop_tired": ["Åh, pyha, jeg ka' snart ikke mere.", "Vent lige lidt, jeg har sidestik!", "Jeg er altså for gammel til det her."],
 "cop_got": ["Så har vi dig! Du er anholdt.", "Sådan! Nu ska' du med på stationen.", "Færdig med at løbe. Du er anholdt."],
 "cop_lost": ["Nå, han slap væk.", "Vi ta'r ham i morgen."],
 "cop_foot": ["Hov, bliv lige stående der! Vi skal ha' os en snak."],
}
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx"))
for k, L in T.items():
    J["say"][k] = []
    for s in L:
        f = f"{k}_{hashlib.md5(s.encode()).hexdigest()[:8]}.wav"
        with wave.open(os.path.join(OUT, f), "wb") as w: V.synthesize_wav(s, w, syn_config=SynthesisConfig(length_scale=1.06, noise_scale=.6, noise_w_scale=.85))
        J["say"][k].append({"t": s, "f": f})
json.dump(J, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1); print({k: len(v) for k, v in J["say"].items()})
