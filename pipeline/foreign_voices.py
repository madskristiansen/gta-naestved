"""What people say in other countries than Denmark, in their own language with Danish underneath: data/world/npc/<language>/talk.json and one WAV per line.
Kinds are those of npc_voices.py and police_voices.py; a kind that is missing here is said in Danish. The game picks the language by where the
speaker stands (DkGeo::Land and Speech). A language is added by its lines below and its voice in tools/voice/<language>/.
Run: tools/voice/env/Scripts/python -X utf8 pipeline/foreign_voices.py [language]"""
import hashlib, json, os, sys, wave
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VOICE = {"de": "de_DE-thorsten-medium.onnx", "pl": "pl_PL-darkman-medium.onnx", "uk": "uk_UA-ukrainian_tts-medium.onnx", "es": "es_ES-davefx-medium.onnx"}   # all CC0
SMALL = {"uk"}   # voices that have learnt small letters only
WHO = {"uk": 1}   # which speaker, where a voice has several
ASK = [["who", "Hvem er du?"], ["doing", "Hvad laver du?"], ["way", "Hvilken vej er der hjem til Danmark?"], ["car", "Hvad siger du til min bil?"], ["weather", "Sikke et vejr, hva'?"], ["bye", "Farvel"]]
NAMES = {"de": ["Jürgen", "Uwe", "Karl-Heinz", "Günter", "Holger", "Dieter", "Hans-Peter", "Klaus"],
         "pl": ["Marek", "Zbyszek", "Andrzej", "Staszek", "Krzysztof", "Jacek", "Tadeusz", "Wojtek"], "uk": ["Mykola", "Petro", "Vasyl", "Ivan", "Stepan", "Andrij", "Oleh", "Bohdan"], "es": ["Paco", "Manolo", "José Luis", "Antonio", "Pepe", "Javier", "Ramón", "Jordi"]}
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

SAY["pl"] = {
 "hello": [("Dzień dobry!", "Goddag!"), ("Cześć! W czym mogę pomóc?", "Hej! Hvad kan jeg hjælpe med?"), ("Dzień dobry. Pan chyba nie stąd?", "Goddag. Du er vist ikke her fra?"), ("O, gość z Danii! Klocki Lego, prawda?", "Åh, en gæst fra Danmark! Legoklodser, ikke?")],
 "who": [("Jestem Marek. Naprawiam wszystko, co się da naprawić.", "Jeg er Marek. Jeg reparerer alt, hvad der kan repareres."), ("Zbyszek. Pracowałem kiedyś w Danii, przy truskawkach.", "Zbyszek. Jeg har engang arbejdet i Danmark, med jordbær."), ("Andrzej. Zbieram grzyby. Nie powiem gdzie.", "Andrzej. Jeg samler svampe. Jeg siger ikke hvor."), ("Staszek. Mieszkam tu od urodzenia.", "Staszek. Jeg har boet her, siden jeg blev født."), ("Krzysztof. Trudno wymówić, wiem.", "Krzysztof. Svært at udtale, det ved jeg godt."), ("Jacek. Moja żona robi najlepsze pierogi w okolicy.", "Jacek. Min kone laver egnens bedste pierogi."), ("Tadeusz. Hoduję gołębie.", "Tadeusz. Jeg holder duer."), ("Wojtek. Tak jak ten niedźwiedź.", "Wojtek. Ligesom bjørnen.")],
 "doing": [("Idę po chleb.", "Jeg går efter brød."), ("Spaceruję. Pogoda jest ładna.", "Jeg går tur. Vejret er pænt."), ("Czekam na szwagra. Miał być godzinę temu.", "Jeg venter på min svoger. Han skulle have været her for en time siden."), ("Nic nie robię i bardzo mi się to podoba.", "Jeg laver ingenting, og det kan jeg rigtig godt lide.")],
 "car": [("Mercedes! Szwagier też taki chciał.", "En Mercedes! Sådan en ville min svoger også have."), ("Ładny samochód. Ile pali?", "Pæn bil. Hvor langt kører den på literen?"), ("Duńskie tablice! Daleko pan zajechał.", "Danske plader! Du er kommet langt.")],
 "weather": [("Będzie padać. Czuję to w kolanie.", "Det bliver regn. Jeg kan mærke det i knæet."), ("Zimą było gorzej.", "Det var værre i vinter."), ("Ładnie dziś, prawda?", "Dejligt i dag, ikke?")],
 "shop": [("Dzień dobry! Co podać?", "Goddag! Hvad skulle det være?"), ("Proszę wejść i się rozejrzeć.", "Kom indenfor, og se dig omkring.")],
 "bye": [("Do widzenia! Szerokiej drogi!", "Farvel! God tur!"), ("Na razie!", "Vi ses!"), ("Do widzenia, i pozdrowienia dla Danii!", "Farvel, og hils Danmark!")],
 "crash": [("Człowieku, co ty robisz? Tam ludzie mieszkają!", "Menneske, hvad laver du? Der bor folk derinde!"), ("Matko kochana! Moja ściana!", "Du milde! Min væg!")],
 "close": [("Uważaj, jak jedziesz!", "Se dig for, når du kører!"), ("Powoli! Tu chodzą ludzie!", "Langsomt! Her går der folk!")],
 "way": [(f"Do Danii? Cały czas na {d}, a potem niech pan zapyta jeszcze raz.", f"Til Danmark? Hele tiden mod {k}, og så skal du spørge igen.") for d, k in zip(["północ", "północny wschód", "wschód", "południowy wschód", "południe", "południowy zachód", "zachód", "północny zachód"], ["nord", "nordøst", "øst", "sydøst", "syd", "sydvest", "vest", "nordvest"])] + [("Do Danii? Przecież pan tu jest!", "Til Danmark? Der er du jo!")],
 "cop_stop": [("Dzień dobry, policja. Wie pan, jak szybko pan jechał?", "Goddag, politiet. Ved du, hvor hurtigt du kørte?"), ("Proszę wyłączyć silnik. Prawo jazdy i dokumenty.", "Sluk motoren. Kørekort og papirer.")],
 "cop_arrest": [("Wystarczy. Jest pan zatrzymany.", "Så er det nok. Du er anholdt."), ("Proszę wysiąść. Pojedzie pan z nami.", "Stig ud. Du skal med os.")],
 "cop_foot": [("Proszę się zatrzymać. Musimy porozmawiać.", "Stands lige. Vi skal tale sammen.")],
 "cop_halt": [("Stój! Policja!", "Stop! Politi!"), ("Proszę się zatrzymać! Policja!", "Stands! Politi!")],
 "cop_run": [("To nie ma sensu, widzimy pana!", "Det nytter ikke, vi kan se dig!"), ("Stój, mówię!", "Stop, siger jeg!")],
 "cop_tired": [("Chwileczkę, muszę złapać oddech.", "Lige et øjeblik, jeg skal have pusten."), ("Jestem na to za stary.", "Det her er jeg for gammel til.")],
 "cop_got": [("Mamy pana! Jest pan zatrzymany.", "Så har vi dig! Du er anholdt."), ("No i koniec biegania.", "Så er det slut med at løbe.")],
 "cop_lost": [("Uciekł nam.", "Han slap fra os."), ("Trudno. Znajdziemy go jutro.", "Nå. Vi finder ham i morgen.")],
 "crew_look": [("Kto ją przewrócił?", "Hvem har væltet den?"), ("To już trzecia w tym tygodniu.", "Det er allerede den tredje i denne uge.")],
 "crew_done": [("Gotowe. Stoi prosto.", "Færdig. Den står lige."), ("No, zrobione. Teraz kawa.", "Så er det klaret. Nu kaffe.")],
}
SAY["uk"] = {
 "hello": [("Добрий день!", "Goddag!"), ("Вітаю! Чим можу допомогти?", "Hej! Hvad kan jeg hjælpe med?"), ("Добрий день. Ви, мабуть, здалеку?", "Goddag. Du kommer vist langvejs fra?"), ("З Данії? Ласкаво просимо!", "Fra Danmark? Velkommen!")],
 "who": [("Я Микола. Маю пасіку, двадцять вуликів.", "Jeg er Mykola. Jeg har bier, tyve stader."), ("Петро. Усе життя працюю на землі.", "Petro. Jeg har arbejdet med jorden hele livet."), ("Мене звати Василь. Я вчитель, навчаю математики.", "Jeg hedder Vasyl. Jeg er lærer, jeg underviser i matematik."), ("Іван. Тут мене всі знають.", "Ivan. Her kender alle mig."), ("Степан. Граю на бандурі, коли сусіди дозволяють.", "Stepan. Jeg spiller bandura, når naboerne tillader det."), ("Я Андрій. Лагоджу трактори.", "Jeg er Andrij. Jeg reparerer traktorer."), ("Олег. Воджу потяги.", "Oleh. Jeg kører tog."), ("Богдан. Моя бабуся варить найкращий борщ.", "Bohdan. Min bedstemor koger den bedste borsjtj.")],
 "doing": [("Іду по хліб.", "Jeg går efter brød."), ("Гуляю трохи. Свіже повітря корисне.", "Jeg går lidt tur. Frisk luft er sundt."), ("Чекаю на друга.", "Jeg venter på en ven."), ("Саджу соняшники. Багато соняшників.", "Jeg sår solsikker. Mange solsikker.")],
 "car": [("Гарна машина!", "Flot bil!"), ("Данські номери! Довга була дорога?", "Danske plader! Var det en lang tur?"), ("Мерседес? Мій трактор сильніший.", "En Mercedes? Min traktor er stærkere.")],
 "weather": [("Гарна погода для поля.", "Godt vejr for marken."), ("Буде дощ. Це добре для пшениці.", "Der kommer regn. Det er godt for hveden."), ("Сьогодні чудовий день.", "Det er en dejlig dag i dag.")],
 "shop": [("Добрий день! Що бажаєте?", "Goddag! Hvad kunne du tænke dig?"), ("Заходьте, будь ласка.", "Kom indenfor.")],
 "bye": [("До побачення! Щасливої дороги!", "Farvel! God rejse!"), ("Бувайте здорові!", "Hav det godt!"), ("До побачення, і вітання Данії!", "Farvel, og hils Danmark!")],
 "crash": [("Що ви робите? Там же люди живуть!", "Hvad laver du? Der bor jo folk!"), ("Ой, лишенько! Моя стіна!", "Åh nej! Min væg!")],
 "close": [("Обережно!", "Pas på!"), ("Повільніше! Тут люди ходять!", "Langsommere! Her går der folk!")],
 "way": [(f"До Данії? Весь час на {d}. Дорога далека.", f"Til Danmark? Hele tiden mod {k}. Der er langt.") for d, k in zip(["північ", "північний схід", "схід", "південний схід", "південь", "південний захід", "захід", "північний захід"], ["nord", "nordøst", "øst", "sydøst", "syd", "sydvest", "vest", "nordvest"])] + [("До Данії? Ви вже там!", "Til Danmark? Du er der allerede!")],
 "cop_stop": [("Добрий день, поліція. Ви знаєте, як швидко їхали?", "Goddag, politiet. Ved du, hvor hurtigt du kørte?"), ("Вимкніть двигун, будь ласка. Ваші документи.", "Sluk motoren. Dine papirer, tak.")],
 "cop_arrest": [("Досить. Вас затримано.", "Så er det nok. Du er anholdt.")],
 "cop_foot": [("Зачекайте, будь ласка. Треба поговорити.", "Vent lige. Vi skal tale sammen.")],
 "cop_halt": [("Стій! Поліція!", "Stop! Politi!")],
 "cop_run": [("Зупиніться! Ми вас бачимо!", "Stop! Vi kan se dig!")],
 "cop_tired": [("Зачекайте, я віддихаюся.", "Vent, jeg skal lige have pusten.")],
 "cop_got": [("Ось і все. Вас затримано.", "Så er det slut. Du er anholdt.")],
 "cop_lost": [("Утік. Ну, нічого.", "Han slap væk. Nå, pyt.")],
 "crew_look": [("Хто це її збив?", "Hvem har kørt den ned?")],
 "crew_done": [("Готово. Стоїть рівно.", "Færdig. Den står lige."), ("Усе. Тепер можна й кави.", "Så. Nu kan vi få kaffe.")],
}
SAY["es"] = {
 "hello": [("¡Hola, buenas!", "Hej, goddag!"), ("¡Buenas! ¿En qué le puedo ayudar?", "Goddag! Hvad kan jeg hjælpe med?"), ("Hola. Usted no es de aquí, ¿verdad?", "Hej. Du er ikke her fra, vel?"), ("¿Danés? ¡Con este sol se va a poner como una gamba!", "Dansker? I den sol bliver du rød som en reje!")],
 "who": [("Soy Paco. Tengo el bar de la esquina.", "Jeg er Paco. Jeg har baren på hjørnet."), ("Manolo. Jubilado y muy ocupado.", "Manolo. Pensioneret og meget optaget."), ("José Luis. Juego a la petanca todos los días.", "José Luis. Jeg spiller petanque hver dag."), ("Antonio. Pescador, como mi padre.", "Antonio. Fisker, ligesom min far."), ("Pepe. Aquí me conoce todo el mundo.", "Pepe. Her kender alle mig."), ("Javier. Llego tarde, pero llego.", "Javier. Jeg kommer for sent, men jeg kommer."), ("Ramón. Cultivo naranjas.", "Ramón. Jeg dyrker appelsiner."), ("Jordi. La paella la hago yo.", "Jordi. Det er mig, der laver paellaen.")],
 "doing": [("Dar una vuelta antes de comer.", "Går en tur, inden vi skal spise."), ("Voy a por pan.", "Jeg går efter brød."), ("Esperar a que pase el calor.", "Venter på, at varmen går over."), ("Nada, y después, la siesta.", "Ingenting, og bagefter siesta.")],
 "car": [("¡Un Mercedes! Qué elegante.", "En Mercedes! Hvor elegant."), ("¿Ha venido conduciendo desde Dinamarca? ¡Madre mía!", "Er du kørt hele vejen fra Danmark? Du godeste!"), ("Bonito coche. Póngalo a la sombra.", "Flot bil. Stil den i skyggen.")],
 "weather": [("Hace calor, pero esto no es nada.", "Det er varmt, men det her er ingenting."), ("Hoy se está muy bien.", "I dag er det dejligt."), ("Si llueve, lo celebramos.", "Hvis det regner, så fejrer vi det.")],
 "shop": [("¡Buenas! ¿Qué le pongo?", "Goddag! Hvad skulle det være?"), ("Pase, pase, y mire lo que quiera.", "Kom ind, kom ind, og kig, så meget du vil.")],
 "bye": [("¡Adiós! ¡Buen viaje!", "Farvel! God rejse!"), ("¡Hasta luego!", "Vi ses!"), ("¡Adiós, y recuerdos a Dinamarca!", "Farvel, og hils Danmark!")],
 "crash": [("¿Pero qué hace, hombre? ¡Ahí vive gente!", "Hvad laver du dog, mand? Der bor folk derinde!"), ("¡Ay, mi pared!", "Av, min væg!")],
 "close": [("¡Cuidado, hombre!", "Pas på, mand!"), ("¡Más despacio, que no hay prisa!", "Langsommere, det haster jo ikke!")],
 "way": [(f"¿A Dinamarca? Siempre hacia {d}. Llévese agua.", f"Til Danmark? Hele tiden mod {k}. Tag vand med.") for d, k in zip(["el norte", "el noreste", "el este", "el sureste", "el sur", "el suroeste", "el oeste", "el noroeste"], ["nord", "nordøst", "øst", "sydøst", "syd", "sydvest", "vest", "nordvest"])] + [("¿Dinamarca? ¡Pero si ya está allí!", "Danmark? Der er du jo allerede!")],
 "cop_stop": [("Buenos días. ¿Sabe a qué velocidad iba?", "Goddag. Ved du, hvor hurtigt du kørte?"), ("Apague el motor, por favor. Carné y papeles del coche.", "Sluk motoren. Kørekort og bilens papirer.")],
 "cop_arrest": [("Se acabó. Queda detenido.", "Så er det slut. Du er anholdt.")],
 "cop_foot": [("Espere un momento. Tenemos que hablar.", "Vent lige et øjeblik. Vi skal tale sammen.")],
 "cop_halt": [("¡Alto! ¡Policía!", "Stop! Politi!")],
 "cop_run": [("¡Pare, que le estamos viendo!", "Stop, vi kan se dig!")],
 "cop_tired": [("Un momento, que me ahogo.", "Lige et øjeblik, jeg får ikke luft."), ("Con este calor no se puede correr.", "I den varme kan man ikke løbe.")],
 "cop_got": [("¡Ya le tenemos! Queda detenido.", "Så har vi dig! Du er anholdt.")],
 "cop_lost": [("Se ha escapado.", "Han slap væk.")],
 "crew_look": [("¿Quién la ha tirado?", "Hvem har væltet den?")],
 "crew_done": [("Ya está. Derechita.", "Så. Helt lige."), ("Listo. Ahora, un café.", "Færdig. Nu en kop kaffe.")],
}


def make(lang):
    from piper_tts import PiperVoice, SynthesisConfig
    V = PiperVoice.load(os.path.join(R, "tools", "voice", lang, VOICE[lang])); out = os.path.join(R, "data", "world", "npc", lang); os.makedirs(out, exist_ok=True); talk, keep, n = {}, {"talk.json"}, 0
    for k, L in SAY[lang].items():
        for text, da in L:
            say = text.lower() if lang in SMALL else text; f = f"{k}_{hashlib.md5(say.encode()).hexdigest()[:8]}.wav"; p = os.path.join(out, f); keep.add(f)
            if not os.path.exists(p):
                with wave.open(p, "wb") as w: V.synthesize_wav(say, w, syn_config=SynthesisConfig(length_scale=1.02, speaker_id=WHO.get(lang)))
            with wave.open(p) as w: s = w.getnframes() / w.getframerate(); n += s; assert .3 < s < 12, (text, s)
            talk.setdefault(k, []).append({"t": text, "d": da, "f": f})
    for f in set(os.listdir(out)) - keep: os.remove(os.path.join(out, f))   # lines no longer said
    json.dump({"ask": ASK, "names": NAMES[lang], "say": talk}, open(os.path.join(out, "talk.json"), "w", encoding="utf-8", newline="\n"), ensure_ascii=False, indent=1); print(lang, sum(map(len, talk.values())), "lines,", round(n), "s,", sum(os.path.getsize(os.path.join(out, f)) for f in keep) // 1024, "KB")


for l in sys.argv[1:] or VOICE: make(l)
