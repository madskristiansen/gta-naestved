"""The register of special cases: what the map of the world contains that the ordinary rules get wrong, how each is known
from the data, and what is done about it. Every cell that is built is looked through (look), and what is found is gathered in
data/atlas/cases.json, so that a case is solved once, by a rule, and not again at every place where it turns up.
A new one: add a line to CASES, with the place where it was first seen. `python -m dkgeo.cases` writes docs/EDGE_CASES.md;
`python -m dkgeo.cases found` says where the open ones are."""
import json, math, sys
from collections import Counter, defaultdict
from pathlib import Path
import numpy as np
import shapely
from shapely import STRtree
from . import roads as R

ROOT = Path(__file__).resolve().parents[2]
yes = lambda t, k: t.get(k) not in (None, "no")
big = lambda t: t.get("highway", "").replace("_link", "") in R.MAJOR | {"motorway", "trunk"}

# id: (state, what is special, how it is handled, first seen, rule on the tags or None when it is found by geometry)
CASES = {
    "pylon": ("done", "The outline of a pylon lies across the road it carries", "carriers in atlas.py: the road is cut out, legs, beams and cables are left", "Storebælt", lambda t: t.get("bridge:support") == "pylon"),
    "pier": ("done", "Piers of a bridge are areas, or missing", "carriers: mapped ones used, others added at even distances, never on a road", "Storebælt", lambda t: t.get("bridge:support") == "pier"),
    "suspension": ("done", "Bridges that hang in cables", "carriers: cables and hangers between pylons", "Storebælt", lambda t: t.get("bridge:structure") == "suspension" and yes(t, "man_made")),
    "cable-stayed": ("partly", "Bridges with slanting cables", "carriers: made, but not yet looked at in the game", "Øresund", lambda t: "cable-stayed" in t.get("bridge:structure", "")),
    "arch": ("open", "Arch and truss bridges get a flat deck and piers", "", "", lambda t: t.get("bridge:structure") in ("arch", "truss", "humpback") and (yes(t, "man_made") or yes(t, "bridge"))),
    "movable": ("open", "Bridges that open; only the one in Næstved does (DkShip)", "", "Næstved", lambda t: t.get("bridge") == "movable" or yes(t, "bridge:movable")),
    "bridge-height": ("done", "Nothing says how high a long bridge is", "spans in atlas.py: clearance from the sea chart, else from bank to bank", "Storebælt", None),
    "bridge-ridge": ("done", "The elevation model has a long bridge as a ridge, which also lifts the sea", "raster.under_high", "Storebælt", None),
    "bridge-bank": ("done", "The bank up to a long bridge was taken for a ridge under it: the deck hung in the air", "raster.under_high keeps it; check_decks.py measures all ends", "Lillebælt", None),
    "nameless": ("done", "Motorways often have no name: the game started beside or under them", "ADkPlayerController::Begin", "Storebælt", None),
    "road-tunnel": ("done", "Main roads in tunnels", "bores in atlas.py, raster.dig: tube, mouths, a hole in the ground; the game knows it is not under water", "Guldborgsund", lambda t: t.get("tunnel") == "yes" and big(t)),
    "small-tunnel": ("open", "Minor roads and paths in tunnels are left out: a gap in the street", "", "", lambda t: t.get("tunnel") == "yes" and yes(t, "highway") and not big(t) and t.get("highway") != "steps"),
    "covered": ("open", "Roads through or under buildings", "", "", lambda t: yes(t, "highway") and (t.get("tunnel") in ("building_passage", "avalanche_protector") or yes(t, "covered"))),
    "toll": ("open", "Toll plazas: the lanes fan out, their markings cross, no booths", "", "Halsskov", lambda t: t.get("barrier") == "toll_booth"),
    "ferry": ("done", "The way goes by ferry", "ferries.py and DkFerry: ships by length, quays, departures, rooms on board", "Rødby", lambda t: t.get("route") == "ferry"),
    "ford": ("open", "Roads through water", "", "", lambda t: yes(t, "ford") and yes(t, "highway")),
    "left-hand": ("open", "Countries that drive on the left", "", "", lambda t: t.get("driving_side") == "left"),
    "no-walking": ("done", "People walked on the motorway", "FDkEdge::Fast in the game", "Halsskov", None),
    "roadless": ("done", "Small islands with houses and not one road", "build.prep and raster.condition_roads do without", "Smålandsfarvandet", None),
    "lanes": ("done", "Cars drove on the line between the lanes of a one-way road", "FDkEdge::Right in the game", "Halsskov", None),
    "map-end": ("done", "The road goes on where the map has not been made", "Horizon in the game brakes, the autopilot too", "Guldborgsund", None),
    "road-in-building": ("done", "A building stands across a main road or the mouth of a tunnel (found by geometry)", "build.prep cuts the road out of it; roofs on posts stay", "Storebælt, Limfjorden", None),
    "bridge-dip": ("done", "The ground falls into the gap before the end of a bridge, and road and deck sank with it", "raster.mend keeps the grade of the road behind", "A 7 at Rendsburg", None),
    "tunnel-lip": ("done", "The ground rises to the lid before the mouth of a tunnel: a step across the road", "raster.mend, turned over", "A 7 in Hamburg", None),
    "house-over-tunnel": ("done", "A house stands over a tunnel: its walls went down through the tube", "mend.tubes: the part over the tube is a piece of its own that begins above the ceiling; paths inside the tube are cut", "Cologne", None),
    "parted-roof": ("done", "A house parted for a road kept its old roof, lying across the road", "mend.piece makes a roof for each part", "Cologne", None),
    "tunnel-fork": ("done", "A tunnel divides under ground: taken for a mouth, so the ground came down into the tube", "atlas.bores: such an end is no mouth, one depth for all three; build.shared: no wall where another tube is", "Planie-Tunnel in Stuttgart", None),
    "tunnel-step": ("done", "After a fork under ground the exit climbed while still inside the main tube: a step of 1 m across the lane", "atlas.settle: the floors of all tubes that are joined are worked out together, with the heights at the mouths given", "Luise-Kiesselbach-Tunnel in Munich", None),
    "ramp-over-tube": ("done", "An open ramp beside or across a tube: the roof of the tube stood in the ramp", "atlas.bores: the lowest ground over the whole width of the tube counts", "Tiergarten tunnel in Berlin", None),
    "tunnel-wedge": ("done", "Where a tunnel bends, daylight shone in through wedges between the pieces of its walls and floor", "DkMesh: pieces share their corners; where another street takes over they overlap a little", "Every bent tunnel, seen in Munich", None),
    "trench-beside-street": ("done", "A narrow way down to a tunnel close beside a street at ground level: the slope between them ends as lumps in the lane", "raster.trenches: on the last 150 m before a mouth only the lane's own height counts inside it; build: no paving there that hangs over the slope", "Bad Godesberger Tunnel", None),
    "mouth-beside-tube": ("done", "The mouth of a ramp lies against another tube, and its floor was up to 1.5 m higher than the one beside it", "atlas.bores: such a mouth follows the tube beside it, and the road outside is led down over 90 m (raster.sink)", "Bad Godesberger Tunnel", None),
    "ground-through-tube": ("done", "An open way down lies against a tube under ground: the slope came through the tube as a bank across the lane", "raster.dig: there the tube stands free, and no ground or paving lies where the slope climbs onto its lid", "Bad Godesberger Tunnel", None),
    "street-over-mouth": ("done", "A street that passes above the mouth of a tunnel was made even, and lifted the ground in the lane below it", "mend: on the last 60 m before a mouth no other street may lift the ground in the lane", "Bad Godesberger Tunnel; 283 blocks of Denmark and Germany", None),
    "portal-slab": ("done", "The slab at the mouth of a steep tunnel was level: its inner end stood up in the lane, and its side lay across the lane of the next tube", "DkMesh: the inner half sinks with the road, and it is no wider than the walls beside the mouth", "Bad Godesberger Tunnel, Dusseldorf", None),
    "tunnel-twins": ("done", "Several tubes side by side: the wall around one mouth stood across the next", "build.prep: wings", "The Elbe tunnel", None),
    "bridge-fork": ("done", "Three bridges meet in the air where a motorway divides", "raster.bridge_ends takes no ground there", "A 49 at Kassel", None),
    "bridge-tree": ("done", "A forest grows through a bridge", "no forest within 3.5 m of a deck", "Le Perthus", None),
    "bridge-side": ("done", "The railing of a deck stands in the carriageway beside it", "build.prep leaves it out where the other is at the same height", "C-33 in Barcelona", None),
    "placement": ("open", "The line of the map is not the middle of the road (placement=right_of:1, common in Germany)", "", "A 7 near Hannover: the two halves of the motorway lie too close", None),
    "island": ("partly", "Small roads at the edge of the map lead nowhere", "the autopilot says how far away the route begins; the road stays an island until more is made", "Slagelse", None),
    "bridge-hump": ("done", "A road under a bridge climbs the bank of the bridge on both sides and drops 2 to 4 m into the opening, as a coarse elevation model mixes the two", "raster.below: within 110 m of the bridge the road keeps to the lower hull of its heights, over the joints of its ways; what joins it comes down with it", "Aalborg, motorway under a bridge", None),
    "bridge-cut": ("done", "The opening for the street below is dug into the end of the street above, a hole of a few metres where the deck ends", "raster.clear_bridges: the first 15 m after a bridge are left as they were, except where a street lies below", "Aalborg, Østre Alle", None),
    "median": ("done", "The strip between the two carriageways of a motorway was paved over where it is narrower than 5 m, by the rounding of kerb corners", "roads.medians: grass between two carriageways that go opposite ways, and a guard rail in the middle of fast ones", "Sydmotorvejen near Næstved", None),
    "mast-kinds": ("done", "Every mast, chimney and water tower was the same concrete pole, though more than half of the masts of a country carry lamps", "build: ty, what the map says of its type; DkMesh.Props: lamp mast, lattice mast, chimney or water tower, with a lamp mast where nothing is said", "Aarhus, a car park full of chimneys", None),
    "quay-mound": ("done", "At a quay with two storeys the elevation model has the upper ramp as a mound on the lower road", "FDkFerryStore::Cut takes it away; two ramps, one for each car deck", "Rødby", None),
    "ditch-bridge": ("done", "A short bridge ends at the bottom of the ditch it crosses, as its end in the map lies there: steps of 2 to 3 m", "mend.py on the finished blocks: deck and ground raised to where the road goes on", "Næstvedvej near Lundby", None),
    "low-deck": ("done", "A bridge hangs so low over a road that no car gets under", "mend.py: the road goes down under it", "Copenhagen", None),
    "house-on-minor-road": ("done", "A house, fence or hedge stands across a small road", "mend.py: the house is parted, the others get a gap; a road that ends inside, as in a garage, is left", "Lundby", None),
    "road-in-water": ("done", "A road runs through what the map or the elevation model says is water", "mend.py: raised to 0.6 m over it", "Rødby", None),
    "road-step": ("open", "A main road changes height more steeply than 14 % (found by geometry)", "", "", None),
    "house-church": ("done", "A church, a castle or a town hall looks like no other house", "Every face of the official 3D model where there is one (roofs.py); otherwise walls, roof and tower by country and latitude (ChurchStyle in DkMesh.cpp)", "Cologne Cathedral", None),
    "house-inside": ("done", "Towers and annexes of a church drawn as houses of their own in OpenStreetMap, perhaps in the next tile", "Left out when they stand in a shape from a 3D model", "Cologne Cathedral, north tower", None),
    "unknown": ("open", "A value of bridge, tunnel, bridge:structure or highway that no rule knows", "", "", None),
}
KNOWN = {"bridge": {"yes", "no", "viaduct", "movable", "boardwalk", "aqueduct", "cantilever", "covered", "trestle", "low_water_crossing"}, "tunnel": {"yes", "no", "building_passage", "culvert", "covered", "avalanche_protector", "flooded"},
         "bridge:structure": {"beam", "suspension", "cable-stayed", "arch", "truss", "humpback", "simple-suspension", "floating"}}


def look(els, prep, nav, grid_z, inside):
    """What is special in a cell: {case: [how many, [up to 5 places as x, y, OSM id]]}. inside(x, y): whether it is this cell's."""
    from .region import TO_UTM
    n, at = Counter(), defaultdict(list)

    def add(k, x, y, id):
        if not inside(x, y): return
        n[k] += 1
        if len(at[k]) < 5: at[k].append([round(x), round(y), id])
    for e in els:
        t = e["tags"]; hit = [k for k, c in CASES.items() if c[4] and c[4](t)] + (["unknown"] if any(k in t and set(t[k].split(";")) - v for k, v in KNOWN.items()) else [])
        if not hit: continue
        g = (e["lon"], e["lat"]) if e["type"] == "node" else (e["geometry"] if e["type"] == "way" else e["members"][0]["geometry"])[0]; x, y = TO_UTM.transform(*g[:2])
        for k in hit: add(k, x, y, e["id"])
    B = [b["p"] for b in prep["blds"] if not b["open"]]; tr = STRtree(B)
    for e in nav["edges"]:
        if not e["car"] or not big(dict(highway=e["c"])): continue
        l = shapely.LineString(e["p"])
        if not e.get("t") and not e.get("dz"):
            for i in tr.query(l, "intersects"):
                x = l.intersection(B[i])
                if x.length > 3: add("road-in-building", x.centroid.x, x.centroid.y, e["id"])
            s = np.arange(0, l.length, 6.); P = shapely.get_coordinates(shapely.line_interpolate_point(l, s))
            if len(P) > 1:
                z = grid_z(P[:, 0], P[:, 1]); k = int(np.argmax(np.abs(np.diff(z))))
                if abs(z[k + 1] - z[k]) > .14 * 6: add("road-step", *P[k], e["id"])
    return {k: [n[k], at[k]] for k in n}


def gather(work, out):
    """One list of all cells, for `found` and for whoever wants to solve the next one."""
    S = {}
    for p in sorted(work.glob("cases_*.json")):
        for k, (n, at) in json.loads(p.read_text("utf-8")).items(): s = S.setdefault(k, [0, []]); s[0] += n; s[1] = (s[1] + [[p.stem[6:].split("_")[0], *a] for a in at])[:40]
    out.write_text(json.dumps(S, separators=(",", ":")), "utf-8"); return S


def document():
    L = ["# Special cases", "", "Made by `python -m dkgeo.cases` from the register in `pipeline/dkgeo/cases.py`; change it there.", "",
         "The world is made from data by rules. Where a rule goes wrong, the case goes into the register with a way to find it in the data, and is solved by a rule for all places at once. Every cell is looked through when it is built; `python -m dkgeo.cases found` says where the open ones are.", "", "| Case | State | What is special | What is done | First seen |", "|---|---|---|---|---|"]
    L += [f"| `{k}` | {c[0]} | {c[1]} | {c[2] or '-'} | {c[3] or '-'} |" for k, c in sorted(CASES.items(), key=lambda i: ("open", "partly", "done").index(i[1][0]))]
    (ROOT / "docs/EDGE_CASES.md").write_text("\n".join(L) + "\n", "utf-8", newline="\n")


# ------------------------------------------------------------------ looks
# Not every bridge and tunnel is to look like the first one that was made. What the map says comes first, then the ways of
# the country, then a choice that is always the same for the same structure.
LOOK = {"dk": dict(pier=("wall", "wall", "twin"), lining=(0, 0, 1, 2)), "de": dict(pier=("twin", "wall", "round"), lining=(1, 0, 3)), "fr": dict(pier=("round", "wall"), lining=(3, 1)), "es": dict(pier=("twin", "round"), lining=(3, 2)), None: dict(pier=("wall", "twin", "round"), lining=(0, 1, 2, 3))}


def style(what, id, tags, country=None):
    c = LOOK.get(country) or LOOK[None]; m = tags.get("bridge:support:shape") or tags.get("material")
    if what == "pier" and m in ("steel", "metal"): return "twin"
    return c[what][(int(id) * 2654435761 >> 7) % len(c[what])]


if __name__ == "__main__":
    if sys.argv[1:] == ["found"]:
        for k, (n, at) in sorted(json.loads((ROOT / "data/atlas/cases.json").read_text("utf-8")).items(), key=lambda i: -i[1][0]): print(f"{CASES[k][0]:7}{n:7} {k:18}", *(f"{z}:{x},{y}" for z, x, y, _ in at[:3]))
    else: document()
