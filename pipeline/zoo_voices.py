"""What the animals of the zoo, the inspector and the daughter say there: the local Danish voice (Piper, CC0 data) re-voiced per animal with the WORLD vocoder.
Entirely invented; nobody real is quoted or imitated. Adds zoo_* and girl_zoo to talk.json. Run after npc_voices.py: tools/voice/env/Scripts/python pipeline/zoo_voices.py"""
import json, os, wave, hashlib, io, numpy as np, pyworld as pw
from piper_tts import PiperVoice, SynthesisConfig
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(R, "data", "world", "npc")
# kind: (pitch, length of the throat (higher = smaller animal), liveliness, tempo), lines
T = {
 "zoo_cubs": ((2.5, 1.32, 1.35, 1.0), ["Klap et menneske! Kun tusind kroner!", "Stå stille, menneske. Do er så blød! | Stå stille, menneske. Du er så blød!", "Tilladelse? Næ. De' må do itte sige te' nogen. | Tilladelse? Næ. De må du itte sige te nogen."]),
 "zoo_skunk": ((1.7, 1.2, 1.1, 1.1), ["Fem komma syv kilo skunk? Ja. De' er mæ. Jæ har taget lidt på. | Fem komma syv kilo skunk? Ja. De er mæ. Jæ har taget lidt på.", "Hvorfor kommer politiet altid herud? Jæ er da bare et stinkdyr!"]),
 "zoo_coati": ((2.05, 1.22, 1.3, .92), ["Den toiletvogn? Den fandt vi bare, do! | Den toiletvogn? Den fandt vi bare du!", "Løb, drenge! Der er en, der ska' tisse! | Løb, drenge! Der er en, der ska tisse!", "Vi har den kun te' låns! | Vi har den kun te låns!"]),
 "zoo_monkey": ((1.85, 1.15, 1.4, .95), ["Støt aberne! Alle pengene går te' bananer. | Støt aberne! Alle pengene går te bananer.", "Regnskabet? De' har vi spist. | Regnskabet? De har vi spist."]),
 "zoo_camel": ((.80, .86, .9, 1.25), ["Goddaw. Jæ er direktøren. Ingen kommentarer.", "Vi har holdt møde. Alle stemte for mere hø.", "Ska' do klage, så stil dæ bagerst i køen. Bag ved æslet. | Ska du klage, så stil dæ bagerst i køen. Bag ved æslet."]),
 "zoo_goat": ((1.35, 1.1, 1.5, 1.05), ["Mæææ. Jæ mener: goddaw. | Mæ æ æ. Jæ mener, goddaw.", "Har do noed brød? Eller et kort? Jæ spiser osse kort. | Har du noed brød? Eller et kort? Jæ spiser osse kort."]),
 "zoo_donkey": ((.92, .92, 1.0, 1.15), ["Jæ går ingen steder. De' har jæ skrevet te' ledelsen. | Jæ går ingen steder. De har jæ skrevet te ledelsen."]),
 "zoo_tiger": ((.68, .80, .9, 1.2), ["Rolig nu. Jæ er blevet vegetar. Næsten.", "Dér er hegnet. Do bliver på din side, å jæ bliver på min. | Der er hegnet. Du bliver på din side, å jæ bliver på min."]),
 "zoo_roo": ((1.2, 1.05, 1.2, .95), ["Hop hop! Vi har møde klokken tre!"]),
 "zoo_alpaca": ((1.5, 1.1, 1.0, 1.1), ["Sikke noed hår do har. Hvem klipper dæ? | Sikke noed hår du har. Hvem klipper dæ?"]),
 "zoo_emu": ((1.25, 1.0, .7, 1.2), ["Jæ er itte en struds. De' har jæ sagt tusind gange. | Jæ er itte en struds. De har jæ sagt tusind gange."]),
 "zoo_pig": ((.95, .95, 1.2, 1.1), ["Øf. Der er kø ve' mudderet. | Øf. Der er kø ve mudderet."]),
 "zoo_ctrl": ((1.0, 1.0, 1.0, 1.08), ["Goddaw. Jæ kommer fra kontrollen. Her er fem sager, å itte et menneske å tale med. Ka' do itte hjælpe mæ? | Goddaw. Jæ kommer fra kontrollen. Her er fem sager, å itte et menneske å tale med. Ka du itte hjælpe mæ?", "Der mangler stadig noed. Gå en runde te', do. | Der mangler stadig noed. Gå en runde te du.", "Nå. Dyrene har styr på sagerne. Så får de sgu en glad smiley!"]),
 "girl_zoo": ((2.25, 1.24, 1.25, 1.02), ["Far! Kamelen snakker!", "Må vi tage en næsebjørn med hjem?", "Puha, hvor den lugter!", "Far! De stjæler toilettet!"]),
}
V = PiperVoice.load(os.path.join(R, "tools", "voice", "da_DK-talesyntese-medium.onnx")); p = os.path.join(OUT, "talk.json"); J = json.load(open(p, encoding="utf-8")); n = 0
def voice(x, fs, up, tract, lively):
    f0, t = pw.harvest(x, fs, f0_floor=60, f0_ceil=400); f0 = pw.stonemask(x, f0, t, fs); sp = pw.cheaptrick(x, f0, t, fs); ap = pw.d4c(x, f0, t, fs)
    v = f0 > 0; m = np.exp(np.log(f0[v]).mean()); g = np.where(v, m * up * (np.maximum(f0, 1) / m) ** lively, 0); k = np.arange(sp.shape[1]); q = np.minimum(k / tract, k[-1])
    sp = np.exp(np.stack([np.interp(q, k, np.log(s)) for s in sp])); ap = np.stack([np.interp(q, k, a) for a in ap]); return pw.synthesize(g, np.ascontiguousarray(sp), np.ascontiguousarray(np.clip(ap, 0, 1)), fs)
for k, (par, L) in T.items():
    J["say"][k] = []
    for s in L:
        text, _, say = s.partition(" | "); say = say or text; f = f"{k}_{hashlib.md5((say + str(par)).encode()).hexdigest()[:8]}.wav"; J["say"][k].append({"t": text, "f": f}); n += 1
        if os.path.exists(os.path.join(OUT, f)): continue
        b = io.BytesIO()
        with wave.open(b, "wb") as w: V.synthesize_wav(say, w, syn_config=SynthesisConfig(length_scale=par[3], noise_scale=.75, noise_w_scale=.9))
        b.seek(0)
        with wave.open(b) as w: fs = w.getframerate(); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float) / 32768
        y = x if k == "zoo_ctrl" else voice(x, fs, *par[:3]); y = y / max(1e-6, np.abs(y).max()) * .85
        with wave.open(os.path.join(OUT, f), "wb") as w: w.setnchannels(1); w.setsampwidth(2); w.setframerate(fs); w.writeframes((y * 32767).astype(np.int16).tobytes())
json.dump(J, open(p, "w", encoding="utf-8"), ensure_ascii=False, indent=1); print(n, "lines")
