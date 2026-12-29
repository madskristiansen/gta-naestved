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
| `ferry` | open | The way goes by ferry | - | - |
| `ford` | open | Roads through water | - | - |
| `left-hand` | open | Countries that drive on the left | - | - |
| `road-in-building` | open | A building stands across a main road (found by geometry) | - | Storebælt |
| `road-step` | open | A main road changes height more steeply than 14 % (found by geometry) | - | - |
| `unknown` | open | A value of bridge, tunnel, bridge:structure or highway that no rule knows | - | - |
| `cable-stayed` | partly | Bridges with slanting cables | carriers: made, but not yet looked at in the game | Øresund |
| `pylon` | done | The outline of a pylon lies across the road it carries | carriers in atlas.py: the road is cut out, legs, beams and cables are left | Storebælt |
| `pier` | done | Piers of a bridge are areas, or missing | carriers: mapped ones used, others added at even distances, never on a road | Storebælt |
| `suspension` | done | Bridges that hang in cables | carriers: cables and hangers between pylons | Storebælt |
| `bridge-height` | done | Nothing says how high a long bridge is | spans in atlas.py: clearance from the sea chart, else from bank to bank | Storebælt |
| `bridge-ridge` | done | The elevation model has a long bridge as a ridge, which also lifts the sea | raster.under_high | Storebælt |
| `road-tunnel` | done | Main roads in tunnels | bores in atlas.py, raster.dig: tube, mouths, a hole in the ground; the game knows it is not under water | Guldborgsund |
| `no-walking` | done | People walked on the motorway | FDkEdge::Fast in the game | Halsskov |
| `lanes` | done | Cars drove on the line between the lanes of a one-way road | FDkEdge::Right in the game | Halsskov |
| `map-end` | done | The road goes on where the map has not been made | Horizon in the game brakes, the autopilot too | Guldborgsund |
