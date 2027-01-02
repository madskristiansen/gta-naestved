# Special cases

Made by `python -m dkgeo.cases` from the register in `pipeline/dkgeo/cases.py`; change it there.

The world is made from data by rules. Where a rule goes wrong, the case goes into the register with a way to find it in the data, and is solved by a rule for all places at once. Every cell is looked through when it is built; `python -m dkgeo.cases found` says where the open ones are.

| Case | State | What is special | What is done | First seen |
|---|---|---|---|---|
| `arch` | open | Arch and truss bridges get a flat deck and piers | - | - |
| `movable` | open | Bridges that open; only the one in Næstved does (DkShip) | - | Næstved |
| `small-tunnel` | open | Minor roads and paths in tunnels are left out: a gap in the street | - | - |
| `covered` | open | Roads through or under buildings | - | - |
| `toll` | open | Toll plazas: the lanes fan out, their markings cross, no booths | - | Halsskov |
| `ford` | open | Roads through water | - | - |
| `left-hand` | open | Countries that drive on the left | - | - |
| `placement` | open | The line of the map is not the middle of the road (placement=right_of:1, common in Germany) | - | A 7 near Hannover: the two halves of the motorway lie too close |
| `road-step` | open | A main road changes height more steeply than 14 % (found by geometry) | - | - |
| `unknown` | open | A value of bridge, tunnel, bridge:structure or highway that no rule knows | - | - |
| `cable-stayed` | partly | Bridges with slanting cables | carriers: made, but not yet looked at in the game | Øresund |
| `island` | partly | Small roads at the edge of the map lead nowhere | the autopilot says how far away the route begins; the road stays an island until more is made | Slagelse |
| `pylon` | done | The outline of a pylon lies across the road it carries | carriers in atlas.py: the road is cut out, legs, beams and cables are left | Storebælt |
| `pier` | done | Piers of a bridge are areas, or missing | carriers: mapped ones used, others added at even distances, never on a road | Storebælt |
| `suspension` | done | Bridges that hang in cables | carriers: cables and hangers between pylons | Storebælt |
| `bridge-height` | done | Nothing says how high a long bridge is | spans in atlas.py: clearance from the sea chart, else from bank to bank | Storebælt |
| `bridge-ridge` | done | The elevation model has a long bridge as a ridge, which also lifts the sea | raster.under_high | Storebælt |
| `bridge-bank` | done | The bank up to a long bridge was taken for a ridge under it: the deck hung in the air | raster.under_high keeps it; check_decks.py measures all ends | Lillebælt |
| `nameless` | done | Motorways often have no name: the game started beside or under them | ADkPlayerController::Begin | Storebælt |
| `road-tunnel` | done | Main roads in tunnels | bores in atlas.py, raster.dig: tube, mouths, a hole in the ground; the game knows it is not under water | Guldborgsund |
| `ferry` | done | The way goes by ferry | ferries.py and DkFerry: ships by length, quays, departures, rooms on board | Rødby |
| `no-walking` | done | People walked on the motorway | FDkEdge::Fast in the game | Halsskov |
| `roadless` | done | Small islands with houses and not one road | build.prep and raster.condition_roads do without | Smålandsfarvandet |
| `lanes` | done | Cars drove on the line between the lanes of a one-way road | FDkEdge::Right in the game | Halsskov |
| `map-end` | done | The road goes on where the map has not been made | Horizon in the game brakes, the autopilot too | Guldborgsund |
| `road-in-building` | done | A building stands across a main road or the mouth of a tunnel (found by geometry) | build.prep cuts the road out of it; roofs on posts stay | Storebælt, Limfjorden |
| `bridge-dip` | done | The ground falls into the gap before the end of a bridge, and road and deck sank with it | raster.mend keeps the grade of the road behind | A 7 at Rendsburg |
| `tunnel-lip` | done | The ground rises to the lid before the mouth of a tunnel: a step across the road | raster.mend, turned over | A 7 in Hamburg |
| `house-over-tunnel` | done | A house stands over a tunnel: its walls went down through the tube | mend.tubes: the part over the tube is a piece of its own that begins above the ceiling; paths inside the tube are cut | Cologne |
| `parted-roof` | done | A house parted for a road kept its old roof, lying across the road | mend.piece makes a roof for each part | Cologne |
| `tunnel-fork` | done | A tunnel divides under ground: taken for a mouth, so the ground came down into the tube | atlas.bores: such an end is no mouth, one depth for all three; build.shared: no wall where another tube is | Planie-Tunnel in Stuttgart |
| `tunnel-step` | done | After a fork under ground the exit climbed while still inside the main tube: a step of 1 m across the lane | atlas.settle: the floors of all tubes that are joined are worked out together, with the heights at the mouths given | Luise-Kiesselbach-Tunnel in Munich |
| `ramp-over-tube` | done | An open ramp beside or across a tube: the roof of the tube stood in the ramp | atlas.bores: the lowest ground over the whole width of the tube counts | Tiergarten tunnel in Berlin |
| `tunnel-wedge` | done | Where a tunnel bends, daylight shone in through wedges between the pieces of its walls and floor | DkMesh: pieces share their corners; where another street takes over they overlap a little | Every bent tunnel, seen in Munich |
| `trench-beside-street` | done | A narrow way down to a tunnel close beside a street at ground level: the slope between them ends as lumps in the lane | raster.trenches: on the last 150 m before a mouth only the lane's own height counts inside it; build: no paving there that hangs over the slope | Bad Godesberger Tunnel |
| `mouth-beside-tube` | done | The mouth of a ramp lies against another tube, and its floor was up to 1.5 m higher than the one beside it | atlas.bores: such a mouth follows the tube beside it, and the road outside is led down over 90 m (raster.sink) | Bad Godesberger Tunnel |
| `ground-through-tube` | done | An open way down lies against a tube under ground: the slope came through the tube as a bank across the lane | raster.dig: there the tube stands free, and no ground or paving lies where the slope climbs onto its lid | Bad Godesberger Tunnel |
| `street-over-mouth` | done | A street that passes above the mouth of a tunnel was made even, and lifted the ground in the lane below it | mend: on the last 60 m before a mouth no other street may lift the ground in the lane | Bad Godesberger Tunnel; 283 blocks of Denmark and Germany |
| `portal-slab` | done | The slab at the mouth of a steep tunnel was level: its inner end stood up in the lane, and its side lay across the lane of the next tube | DkMesh: the inner half sinks with the road, and it is no wider than the walls beside the mouth | Bad Godesberger Tunnel, Dusseldorf |
| `tunnel-twins` | done | Several tubes side by side: the wall around one mouth stood across the next | build.prep: wings | The Elbe tunnel |
| `bridge-fork` | done | Three bridges meet in the air where a motorway divides | raster.bridge_ends takes no ground there | A 49 at Kassel |
| `bridge-tree` | done | A forest grows through a bridge | no forest within 3.5 m of a deck | Le Perthus |
| `bridge-side` | done | The railing of a deck stands in the carriageway beside it | build.prep leaves it out where the other is at the same height | C-33 in Barcelona |
| `bridge-hump` | done | A road under a bridge climbs the bank of the bridge on both sides and drops 2 to 4 m into the opening, as a coarse elevation model mixes the two | raster.below: within 110 m of the bridge the road keeps to the lower hull of its heights, over the joints of its ways; what joins it comes down with it | Aalborg, motorway under a bridge |
| `bridge-cut` | done | The opening for the street below is dug into the end of the street above, a hole of a few metres where the deck ends | raster.clear_bridges: the first 15 m after a bridge are left as they were, except where a street lies below | Aalborg, Østre Alle |
| `median` | done | The strip between the two carriageways of a motorway was paved over where it is narrower than 5 m, by the rounding of kerb corners | roads.medians: grass between two carriageways that go opposite ways, and a guard rail in the middle of fast ones | Sydmotorvejen near Næstved |
| `mast-kinds` | done | Every mast, chimney and water tower was the same concrete pole, though more than half of the masts of a country carry lamps | build: ty, what the map says of its type; DkMesh.Props: lamp mast, lattice mast, chimney or water tower, with a lamp mast where nothing is said | Aarhus, a car park full of chimneys |
| `quay-mound` | done | At a quay with two storeys the elevation model has the upper ramp as a mound on the lower road | FDkFerryStore::Cut takes it away; two ramps, one for each car deck | Rødby |
| `ditch-bridge` | done | A short bridge ends at the bottom of the ditch it crosses, as its end in the map lies there: steps of 2 to 3 m | mend.py on the finished blocks: deck and ground raised to where the road goes on | Næstvedvej near Lundby |
| `low-deck` | done | A bridge hangs so low over a road that no car gets under | mend.py: the road goes down under it | Copenhagen |
| `house-on-minor-road` | done | A house, fence or hedge stands across a small road | mend.py: the house is parted, the others get a gap; a road that ends inside, as in a garage, is left | Lundby |
| `road-in-water` | done | A road runs through what the map or the elevation model says is water | mend.py: raised to 0.6 m over it | Rødby |
| `house-church` | done | A church, a castle or a town hall looks like no other house | Every face of the official 3D model where there is one (roofs.py); otherwise walls, roof and tower by country and latitude (ChurchStyle in DkMesh.cpp) | Cologne Cathedral |
| `house-inside` | done | Towers and annexes of a church drawn as houses of their own in OpenStreetMap, perhaps in the next tile | Left out when they stand in a shape from a 3D model | Cologne Cathedral, north tower |
