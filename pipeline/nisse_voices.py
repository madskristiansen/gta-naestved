"""Spoken lines for the nisser: the local Danish voice (Piper, CC0 data), re-voiced with the WORLD vocoder as somebody small. The game changes the
pitch with age and size. Adds nisse_* to data/world/npc/talk.json. Run after npc_voices.py: tools/voice/env/Scripts/python pipeline/nisse_voices.py"""
import json, os, wave, hashlib, io, numpy as np, pyworld as pw
from piper_tts import PiperVoice, SynthesisConfig
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc")
T = {
 "nisse_hi": ["Goddag, du store!", "Hov! Kan du se mig?", "Pas på, hvor du sætter dine store fødder.", "Har du set min anden vante?", "Vi har altså boet her længere end jer.", "Der dufter af æbleskiver et sted.", "Du siger det ikke til nogen, vel?", "Katten på gården er en slyngel."],
 "nisse_old": ["Jeg er trehundrede og tolv år. Hvad med dig?", "Åh, mine knæ. Det bliver regn.", "I gamle dage satte folk grød ud til os.", "Med en smørklat i midten, tak!", "Jeg har gemt briller et sted. Har du set dem?", "Skægget? Det tog mig hundrede år.", "Den eng der var en sø, da jeg var dreng."],
 "nisse_kid": ["Du er kæmpestor!", "Skal vi lege gemmeleg?", "Min hue er længst!", "Mor siger, vi ikke må tale med mennesker.", "Jeg kan hoppe højere end dig!", "Har du noget slik?", "Jeg er kun fyrre år."],
 "nisse_hole": ["Hvem har gravet hul i min have?", "Pas på! Min stue ligger lige derunder.", "Graver du efter guld? Det har vi flyttet.", "Du fylder det hul igen, ikke?"],
 "nisse_car": ["Hov hov hov!", "Vejen ligger derovre!", "Kør ordentligt, din klodrian!", "Min hue! Du kørte næsten over min hue!"],
}
UP, TRACT, LIVELY = 1.7, 1.17, 1.4
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx")); p = os.path.join(OUT, "talk.json"); J = json.load(open(p, encoding="utf-8")); n = 0
def small(x, fs):
    f0, t = pw.harvest(x, fs, f0_floor=60, f0_ceil=400); f0 = pw.stonemask(x, f0, t, fs); sp = pw.cheaptrick(x, f0, t, fs); ap = pw.d4c(x, f0, t, fs)
    v = f0 > 0; m = np.exp(np.log(f0[v]).mean()); g = np.where(v, m * UP * (np.maximum(f0, 1) / m) ** LIVELY, 0); k = np.arange(sp.shape[1]); q = np.minimum(k / TRACT, k[-1])
    sp = np.exp(np.stack([np.interp(q, k, np.log(s)) for s in sp])); ap = np.stack([np.interp(q, k, a) for a in ap]); return pw.synthesize(g, np.ascontiguousarray(sp), np.ascontiguousarray(np.clip(ap, 0, 1)), fs)
for k, L in T.items():
    J["say"][k] = []
    for s in L:
        f = f"{k}_{hashlib.md5((s + str((UP, TRACT, LIVELY))).encode()).hexdigest()[:8]}.wav"; b = io.BytesIO()
        with wave.open(b, "wb") as w: V.synthesize_wav(s, w, syn_config=SynthesisConfig(length_scale=1.0, noise_scale=.8, noise_w_scale=.95))
        b.seek(0)
        with wave.open(b) as w: fs = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float) / 32768
        y = small(x, fs); y = y / max(1e-6, np.abs(y).max()) * .85; n += 1
        with wave.open(os.path.join(OUT, f), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(fs); w.writeframes((y * 32767).astype(np.int16).tobytes())
        J["say"][k].append({"t": s, "f": f})
json.dump(J, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1); print(n, "lines")
