"""Spoken lines for the player's daughter: the same local Danish voice (Piper, CC0 data), re-voiced as a child with the WORLD vocoder
(higher pitch, livelier melody, shorter vocal tract). Not a recording or a copy of anybody. Adds girl_* to data/world/npc/talk.json.
Run after npc_voices.py: tools/voice/env/Scripts/python pipeline/girl_voices.py"""
import json, os, wave, hashlib, io, numpy as np, pyworld as pw
from scipy.signal import resample_poly
from piper_tts import PiperVoice, SynthesisConfig
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc")
T = {
 "girl_fast": ["Faaar! Du kører alt for stærkt! | Far! Du kører alt for stærkt!", "Far, sæt farten ned!", "Far! Nu stopper du altså!", "Far, der er altså fartgrænse her!", "Aaah! Ikke så hurtigt, far! | Ah! Ikke så hurtigt, far!", "Far, politiet kommer efter os!", "Jeg får ondt i maven, når du kører så stærkt."],
 "girl_crash": ["Far! Pas nu på!", "Av! Far, kig dog på vejen!", "Uha, det bliver dyrt, far."],
 "girl_car": ["Er vi der snart?", "Må jeg vælge musikken? Tryk på Q! | Må jeg vælge musikken? Tryk på ku!", "Kan vi ikke køre til BonBon-Land? | Kan vi ikke køre til Bonbonland?", "Må jeg sidde foran igen i morgen?", "Jeg skal tisse.", "Far, kan vi ikke køre til Lalandia? | Far, kan vi ikke køre til Lalandia?", "Jeg vil i Lalandia! Der er vandrutsjebaner!"],
 "girl_ride": ["Juhuuu! | Juhuu!", "Igen! Igen, far!", "Se mig, far! Uden hænder!", "Det kilder i maven!", "Aaah! Det går stærkt! | Ah! Det går stærkt!", "Kan vi prøve den en gang til?"],
 "girl_boat": ["Må jeg styre, far?", "Se, far, en svane!", "Vandet er koldt!", "Sejler vi helt til Sverige?"],
 "girl_ferry": ["Sejler vi nu, far?", "Kan vi se Tyskland herfra?", "Må vi få en is på færgen?", "Må vi gå op på soldækket?", "Må jeg komme over i legerummet?", "Kan vi tage i Lalandia bagefter?"],
 "girl_dig": ["Må jeg også grave?", "Skal vi grave helt til Kina?", "Skal vi bygge et slot, far?", "Hvad nu hvis vi finder en skat?", "Vi kan bygge et hus til mig!"],
 "girl_ice": ["Mmm! Tak, far!", "Må jeg få en slikkepind bagefter?", "Det er den bedste is i hele verden!"],
 "girl_fly": ["Jeg kan se vores hus!", "Bilerne ligner legetøj!", "Mine ører siger pop!", "Er vi oppe i skyerne nu?"],
 "girl_walk": ["Far, må vi få en is?", "Vent på mig!", "Hvor skal vi hen?", "Skal vi løbe om kap?", "Må vi gå i Bilka?", "Jeg vil gerne i Lalandia, far!", "Skal jeg skifte tøj? Tryk på G! | Skal jeg skifte tøj? Tryk på ge!"],
}
UP, TRACT, LIVELY = 2.25, 1.24, 1.25
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx")); p = os.path.join(OUT, "talk.json"); J = json.load(open(p, encoding="utf-8")); got = []
def child(x, fs):
    f0, t = pw.harvest(x, fs, f0_floor=60, f0_ceil=400); f0 = pw.stonemask(x, f0, t, fs); sp = pw.cheaptrick(x, f0, t, fs); ap = pw.d4c(x, f0, t, fs)
    v = f0 > 0; m = np.exp(np.log(f0[v]).mean()); g = np.where(v, m * UP * (np.maximum(f0, 1) / m) ** LIVELY, 0); k = np.arange(sp.shape[1]); q = np.minimum(k / TRACT, k[-1])
    sp = np.exp(np.stack([np.interp(q, k, np.log(s)) for s in sp])); ap = np.stack([np.interp(q, k, a) for a in ap]); return pw.synthesize(g, np.ascontiguousarray(sp), np.ascontiguousarray(np.clip(ap, 0, 1)), fs), m, np.exp(np.log(g[v]).mean())
for k, L in T.items():
    J["say"][k] = []
    for s in L:
        text, _, say = s.partition(" | "); say = say or text; f = f"{k}_{hashlib.md5((say + str((UP, TRACT, LIVELY))).encode()).hexdigest()[:8]}.wav"; b = io.BytesIO()
        with wave.open(b, "wb") as w: V.synthesize_wav(say, w, syn_config=SynthesisConfig(length_scale=1.02, noise_scale=.75, noise_w_scale=.9))
        b.seek(0)
        with wave.open(b) as w: fs = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float) / 32768
        y, a, c = child(x, fs); y = y / max(1e-6, np.abs(y).max()) * .85; got.append((round(a), round(c), round(len(y) / fs, 1)))
        with wave.open(os.path.join(OUT, f), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(fs); w.writeframes((y * 32767).astype(np.int16).tobytes())
        J["say"][k].append({"t": text, "f": f})
json.dump(J, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1); print(len(got), "lines (pitch before, after, seconds):", got)
