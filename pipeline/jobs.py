"""What can be bought and seen on a tour in a region: jobs.json.gz. Places are looked up by name in the map's own search list.
Run: .venv/Scripts/python.exe jobs.py [region]"""
import glob, gzip, json, os, struct, sys, zlib
R = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "data/world/regions", sys.argv[1] if len(sys.argv) > 1 else "sydsj")
L = lambda n: json.load(gzip.open(os.path.join(R, n), "rt", encoding="utf-8"))
S, Z, P, K = L("search.json.gz"), L("zoo.json.gz"), L("sites.json.gz"), L("park.json.gz")
def at(name): return next([p[2], p[3]] for p in S["places"] if p[0] == name)
def shop(name): return next(list(s[2]) for s in P["shops"] if s[0].lower().startswith(name))
rw = P["runways"][0]; mid = [(rw["a"][i] + rw["b"][i]) / 2 for i in (0, 1)]
# name, place, price, reach in m, what one is told
BUY = [("Grillbaren på havnen", at("Havne Grillen Næstved"), 20000, 45, "Du ejer nu en pølse. Mange pølser."),
 ("Paddehatten", P["marks"][0][1:3], 60000, 90, "Et helt vandtårn. Husk at slukke for hanen."),
 ("Automobilmuseet", at("Næstved Automobilmuseum"), 90000, 60, "Bilerne må ikke køres. Det er det, man siger."),
 ("Kanalhavnen", at("Næstved Kanalhavn"), 110000, 160, "Bådene ligger der stadig. Folk tager dem bare."),
 ("Flyvepladsen", mid, 130000, 320, "Græsset skal slås. Der er meget græs."),
 ("Næstvedsenderen", P["masts"][0][1:3], 150000, 130, "220 meter mast. God udsigt over regningen."),
 ("Banegården", at("Banegårdspladsen"), 200000, 90, "Togene er ikke med i prisen. Forsinkelserne er."),
 ("Zooparken", Z["mid"], 250000, 170, "Dyrene stemte imod handlen."),
 ("Arenaen", at("Arena Næstved"), 300000, 100, "Du har nu pladser nok til alle dine venner."),
 ("Gavnø Slot", at("Gavnø Slot"), 400000, 170, "Et slot. Der trækker lidt fra vinduerne."),
 ("BonBon-Land", at("Bon Bon Land Isslottet"), 500000, 260, "Der er stadig ingen kø."),
 ("Politistationen", [P["police"][0]["x"], P["police"][0]["y"]], 600000, 60, "Du betaler ikke bøder mere. Det ser jo ikke pænt ud."),
 ("Rådhuset", at("Næstved Rådhus"), 1000000, 80, "Tillykke. Du er borgmester i det hele.")]
NOT = [("Holsted Kirke", at("Holsted Kirke"), 50, "Holsted Kirke er ikke til salg. Vi har spurgt."), ("Sankt Peders Kirke", at("Sankt Peders Kirke"), 45, "Sankt Peders Kirke er ikke til salg. Den har stået her i 800 år uden dig.")]
TOUR = [["Paddehatten", *P["marks"][0][1:3]], ["Næstvedsenderen", *P["masts"][0][1:3]], ["BonBon-Land", *at("Bon Bon Land Isslottet")], ["Gavnø Slot", *at("Gavnø Slot")], ["Banegården", *at("Banegårdspladsen")]]
def stops():
    """The real bus stops, from the tiles, inside the region."""
    B, x0, y0, x1, y1 = [], *P["bounds"]
    for f in glob.glob(os.path.join(R, "../../tiles/*.dkt")):
        X, Y = map(int, os.path.basename(f)[:-4].split("_")); d = zlib.decompress(open(f, "rb").read()[4:]); o = 8
        for _ in range(struct.unpack_from("<I", d, 4)[0]):
            t, l = d[o:o + 4].decode("latin1").strip("\0 "), struct.unpack_from("<I", d, o + 4)[0]
            if t == "PRP": B += [[round(q["x"] + X * 500, 1), round(q["y"] + Y * 500, 1)] for q in json.loads(d[o + 8:o + 8 + l]) if q["k"] == "bus_stop"]
            o += 8 + l
    return [b for b in B if x0 < b[0] < x1 and y0 < b[1] < y1]
J = dict(stops=stops(), buy=[dict(name=n, x=p[0], y=p[1], price=k, r=r, say=s) for n, p, k, r, s in BUY], no=[dict(x=p[0], y=p[1], r=r, say=s) for n, p, r, s in NOT], tour=TOUR, air=mid)
with gzip.open(os.path.join(R, "jobs.json.gz"), "wt", encoding="utf-8") as f: json.dump(J, f, ensure_ascii=False)
print(len(BUY), "places,", sum(b[2] for b in BUY), "kr.")
