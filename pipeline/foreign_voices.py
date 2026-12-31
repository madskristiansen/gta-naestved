"""What people say in other countries than Denmark, in their own language with Danish underneath: data/world/npc/<language>/talk.json and one WAV per line.
Kinds are those of npc_voices.py and police_voices.py; a kind that is missing here is said in Danish. The game picks the language by where the
speaker stands (DkGeo::Land and Speech). A language is added by its lines below and its voice in tools/voice/<language>/.
Run: tools/voice/env/Scripts/python -X utf8 pipeline/foreign_voices.py [language]"""
import hashlib, json, os, sys, wave
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VOICE = {"de": "de_DE-thorsten-medium.onnx"}   # CC0
ASK = [["who", "Hvem er du?"], ["doing", "Hvad laver du?"], ["way", "Hvilken vej er der hjem til Danmark?"], ["car", "Hvad siger du til min bil?"], ["weather", "Sikke et vejr, hva'?"], ["bye", "Farvel"]]
NAMES = {"de": ["Jürgen", "Uwe", "Karl-Heinz", "Günter", "Holger", "Dieter", "Hans-Peter", "Klaus"]}
SAY = {"de": {
 "hello": [("Moin!", "Dav!"), ("Guten Tag! Kann ich Ihnen helfen?", "Goddag! Kan jeg hjælpe dig?"), ("Moin, moin. Sie sind aber nicht von hier, oder?", "Dav, dav. Du er da ikke her fra, vel?"), ("Hallo! Ach, ein Däne! Hygge, nicht wahr?", "Hej! Nå, en dansker! Hygge, ikke sandt?"), ("Na, wo kommen Sie denn her?", "Nå, hvor kommer du så fra?")],
 "who": [("Ich heiße Jürgen. Ich mache jeden Sommer Urlaub in Dänemark, immer im selben Ferienhaus.", "Jeg hedder Jürgen. Jeg holder ferie i Danmark hver sommer, altid i det samme sommerhus."), ("Uwe mein Name. Ich war dreißig Jahre bei der Post.", "Uwe er navnet. Jeg var tredive år ved posten."), ("Karl-Heinz. Und das da drüben ist mein Garten. Bitte nicht betreten.", "Karl-Heinz. Og det derovre er min have. Du må ikke gå på græsset."), ("Ich bin der Günter. Mich kennt hier jeder.", "Jeg er Günter. Mig kender alle her."), ("Holger. Ich angele. Beißen tut nichts, aber darum geht es nicht.", "Holger. Jeg fisker. Der er ingen bid, men det er heller ikke det, det drejer sig om."), ("Dieter. Ich passe auf, dass hier alles seine Ordnung hat.", "Dieter. Jeg holder øje med, at alt er i orden her."), ("Hans-Peter. Ich sammle alte Traktoren. Meine Frau sammelt sie nicht.", "Hans-Peter. Jeg samler på gamle traktorer. Det gør min kone ikke."), ("Klaus. Einfach nur Klaus.", "Klaus. Bare Klaus.")],
 "doing": [("Ich gehe spazieren. Der Arzt hat gesagt, zehntausend Schritte.", "Jeg går tur. Lægen sagde ti tusind skridt."), ("Ich hole Brötchen. Sonntags muss man früh da sein.", "Jeg henter rundstykker. Om søndagen skal man være der tidligt."), ("Ich bringe die Flaschen weg. Pfand ist Pfand.", "Jeg afleverer flasker. Pant er pant."), ("Nichts. Und das mit voller Absicht.", "Ingenting. Og det er helt med vilje.")],
 "car": [("Ein Mercedes! Na, da haben Sie ja Geschmack.", "En Mercedes! Så har du da smag."), ("Schönes Auto. Aber der muss mal gewaschen werden.", "Pæn bil. Men den trænger til en vask."), ("Dänisches Kennzeichen! Bei Ihnen kostet so einer ja das Doppelte.", "Dansk nummerplade! Hos jer koster sådan en jo det dobbelte."), ("Und, was schafft der auf der Autobahn?", "Nå, hvad kan den så gøre på motorvejen?")],
 "weather": [("Es gibt kein schlechtes Wetter, nur falsche Kleidung.", "Der findes ikke dårligt vejr, kun forkert tøj."), ("Wind haben wir hier immer. Dafür ist er kostenlos.", "Blæst har vi altid her. Til gengæld er den gratis."), ("Gestern war es besser.", "I går var det bedre.")],
 "shop": [("Guten Tag! Was darf es sein?", "Goddag! Hvad skulle det være?"), ("Kommen Sie ruhig rein und schauen Sie sich um.", "Kom bare indenfor, og se dig omkring."), ("Moin! Karte geht leider nicht, nur bar.", "Dav! Du kan desværre ikke bruge kort, kun kontanter.")],
 "bye": [("Tschüss! Und gute Fahrt!", "Farvel! Og god tur!"), ("Auf Wiedersehen!", "Farvel!"), ("Tschüss, und grüßen Sie mir Dänemark!", "Farvel, og hils Danmark!")],
 "crash": [("Sind Sie verrückt geworden? Da wohnen doch Leute drin!", "Er du blevet tosset? Der bor jo folk derinde!"), ("Um Himmels willen! Die schöne Mauer!", "Du godeste! Den fine mur!"), ("Das melde ich der Versicherung! Schriftlich!", "Det melder jeg til forsikringen! Skriftligt!")],
 "close": [("Hey! Passen Sie doch auf!", "Hey! Se dig dog for!"), ("Langsam! Hier ist Tempo dreißig!", "Langsomt! Her må man køre tredive!"), ("Sagen Sie mal, haben Sie den Führerschein im Lotto gewonnen?", "Sig mig, har du vundet dit kørekort i lotto?")],
 "way": [(f"Dänemark? Immer Richtung {d}, dann können Sie es nicht verfehlen.", f"Danmark? Bare kør mod {k}, så kan du ikke køre forkert.") for d, k in zip(["Norden", "Nordosten", "Osten", "Südosten", "Süden", "Südwesten", "Westen", "Nordwesten"], ["nord", "nordøst", "øst", "sydøst", "syd", "sydvest", "vest", "nordvest"])] + [("Dänemark? Da sind Sie doch schon!", "Danmark? Der er du jo allerede!")],
 "cop_stop": [("Guten Tag. Wissen Sie, wie schnell Sie gefahren sind?", "Goddag. Ved du, hvor hurtigt du kørte?"), ("Motor aus, bitte. Führerschein und Fahrzeugpapiere.", "Sluk motoren. Kørekort og papirer, tak."), ("So, so. Das war wohl etwas flott.", "Så, så. Det gik vist lidt stærkt.")],
 "cop_arrest": [("Das reicht. Sie sind festgenommen. Sie kommen mit auf die Wache.", "Så er det nok. Du er anholdt. Du kommer med på stationen."), ("Steigen Sie bitte aus. Sie kommen mit.", "Stig ud. Du skal med.")],
 "cop_foot": [("Bleiben Sie bitte stehen. Wir müssen uns kurz unterhalten.", "Bliv lige stående. Vi skal have en snak.")],
 "cop_halt": [("Halt! Polizei!", "Stop! Politi!"), ("Stehen bleiben! Polizei!", "Bliv stående! Politi!")],
 "cop_run": [("Bleiben Sie doch stehen!", "Bliv nu stående!"), ("Das hat doch keinen Zweck, wir sehen Sie!", "Det nytter ikke noget, vi kan se dig!"), ("Jetzt reicht es aber!", "Nu kan det være nok!")],
 "cop_tired": [("Moment, ich habe Seitenstechen!", "Lige et øjeblik, jeg har sidestik!"), ("Ich bin zu alt für so etwas.", "Jeg er for gammel til den slags.")],
 "cop_got": [("Hab ich Sie! Sie sind festgenommen.", "Så har jeg dig! Du er anholdt."), ("So. Jetzt geht es auf die Wache.", "Så. Nu går turen til stationen.")],
 "cop_lost": [("Weg ist er. Das gibt ein Formular.", "Han er væk. Det bliver til en formular."), ("Na gut. Morgen ist auch noch ein Tag.", "Nå. I morgen er der atter en dag.")],
 "crew_look": [("Wer hat die denn umgefahren?", "Hvem har dog kørt den ned?"), ("Das ist schon die dritte diese Woche.", "Det er allerede den tredje i denne uge.")],
 "crew_done": [("So. Steht wieder. Genau senkrecht.", "Så. Den står igen. Helt lodret."), ("Fertig. Jetzt erst mal Kaffee.", "Færdig. Nu skal vi have kaffe.")],
}}


def make(lang):
    from piper_tts import PiperVoice, SynthesisConfig
    V = PiperVoice.load(os.path.join(R, "tools", "voice", lang, VOICE[lang])); out = os.path.join(R, "data", "world", "npc", lang); os.makedirs(out, exist_ok=True); talk, keep, n = {}, {"talk.json"}, 0
    for k, L in SAY[lang].items():
        for text, da in L:
            f = f"{k}_{hashlib.md5(text.encode()).hexdigest()[:8]}.wav"; p = os.path.join(out, f); keep.add(f)
            if not os.path.exists(p):
                with wave.open(p, "wb") as w: V.synthesize_wav(text, w, syn_config=SynthesisConfig(length_scale=1.02))
            with wave.open(p) as w: s = w.getnframes() / w.getframerate(); n += s; assert .3 < s < 12, (text, s)
            talk.setdefault(k, []).append({"t": text, "d": da, "f": f})
    for f in set(os.listdir(out)) - keep: os.remove(os.path.join(out, f))   # lines no longer said
    json.dump({"ask": ASK, "names": NAMES[lang], "say": talk}, open(os.path.join(out, "talk.json"), "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1); print(lang, sum(map(len, talk.values())), "lines,", round(n), "s,", sum(os.path.getsize(os.path.join(out, f)) for f in keep) // 1024, "KB")


for l in sys.argv[1:] or VOICE: make(l)
