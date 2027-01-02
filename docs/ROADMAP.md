# Roadmap and status

User decisions: engine is Unreal 5; player starts at an address of their own choice (`%LOCALAPPDATA%/Denmark/personal.ini`), otherwise Axeltorv; **HUD shows the current street**.

- [ ] M1 Geographical foundation: terrain, roads, footprints from real data -> tiles; rendered in the engine
- [ ] M2 Playable: character, one car, collisions, cameras, GPS, HUD (street name, speed, speed limit)
- [ ] M3 Realism   - [ ] M4 Streaming   - [ ] M5 Living city   - [ ] M6 Denmark   - [ ] M7 Gameplay   - [ ] M8 Europe

HUD street name: nearest `nav` edge with a name within ~25 m of the player, preferring the edge aligned with travel
direction, with hysteresis (switch only when another street is closer for > 0.7 s) so it does not flicker at junctions.
Nothing is ticked until it has been run and checked.

## Status 2026-12-26
Done and checked: geographic pipeline for Næstved, 10x10 km, 400 tiles, 63 MB, 27,419 buildings, 21,696 addresses,
21,018 road segments. Integrity check: 0 of 400 tiles with problems, largest height step at tile borders 1 cm.
Checked by eye only at the home street and the town centre, top-down. **Nothing has been rendered in 3D or played yet.**

Known limits: building heights/ages/materials and garden boundaries are mostly inferred; tunnels are skipped;
some large old-town blocks have patchy roof tops.

## Commands (from `pipeline/`)
    .venv/Scripts/python.exe -m dkgeo.build naestved                                  # everything
    .venv/Scripts/python.exe -m dkgeo.build naestved --stage tiles --tiles 1352_12252 # one tile
    .venv/Scripts/python.exe -m dkgeo.inspect_tiles --check
    .venv/Scripts/python.exe -m dkgeo.inspect_tiles --center 675406,6123926 --size 400 --out map.png
New region: add `pipeline/regions/<name>.json` with `center`+`size_km` or `bbox` [south, west, north, east].


## Status 2026-12-26 (Unreal 5.9 build, measured)
Start: `Play.bat`. Build: `game/Denmark/build.bat`. Materials: `game/Denmark/assets.sh`. Tests: `game/Denmark/t.sh "<shots>" "<E,N>" <seconds>`; control test `DKX=-DkKeys bash t.sh "" "" 110`; map checks `python -m dkgeo.inspect_tiles --check` and `python check_props.py`.

Run and checked:
- Tiles stream in Unreal: terrain, roads, kerbs, buildings, hedges, trees, bridges, street furniture. About 95-130 fps at 1600x900 on the RTX 4060 Laptop; game memory 3-5 GB.
- Start on the home street (street taken from the address point nearest the start). HUD: street name, speed, limit, minimap, turn directions, full map, address search.
- Self-driven run the home street -> town centre, 3.5 km: arrived, 0 resets, 1 reverse.
- Controls, by simulated key presses inside the game: walk, first person, jump, enter/leave car, drive, brake, map, search, cameras.

Not checked: real keyboard/mouse/gamepad by a person, typing in the search box, mouse look, map clicking, driving outside the test route, night.

Known faults: hitches up to 0.4 s; grass meets some pavements at a step; long town blocks look uniform; 5 mapped trees and 1 lamp still inside carriageways; test car is 2.35 m wide.
Placeholders: Unreal mannequin and sports car. Missing: traffic, pedestrians, sound, weather, damage, ray-traced light (`r.RayTracing` is off: its shader compile did not finish within 9 minutes with 3 compilers).

## Update 2026-12-26, evening
- Standalone game: `Play.bat` starts `build/Windows/Denmark.exe` (playable after about 5.5 s; it was 41 s through the editor program). Full rebuild `game/Denmark/package.bat` (`-skipbuild` = content only), code-only rebuild `game/Denmark/build_game.bat`. Tests on it: `p.sh`, same arguments as `t.sh`. Start-up picture is not shown in the standalone game yet.
- Wheels no longer come off: physics was switched on a second time after spawn, which released them. Visible wheels are now placed from suspension, steering and roll.
- Lumen with hardware ray tracing is on; 3D grass within 34 m of the viewer, on ground triangles only.
- Measured (test window, pictures 1280x800): 3.5 km the home street to Nygade, arrived, 1 reverse, 82.8 fps average, worst frame 172 ms, 21 frames over 50 ms, peak 4.8 GB, lowest free memory 2.1 GB. Full-screen speed not measured.
- Correction: earlier "1600x900" figures were also taken at 1280x800.

## Status 2026-12-27
Run and checked (packaged game, offscreen, automatic test `-DkLife`, plus pictures):
- Traffic: 16 vehicles around the player (hatchback, estate, van, bus, CLA in other colours), mean 35-42 km/h in town, right lane, no pile-ups seen in 20 s. Hit at 75-85 km/h: becomes a loose body and is pushed away.
- People can be run over (tested at 53-54 km/h): the body goes limp, blood marks on the ground and the car. About 2 in 5 jump aside. Bodies stay up to 3 minutes.
- People's soles are within 0.3 cm of the paving (16 measured).
- Transmitter mast 220.1 m: climbed to 206 m, stood on the top platform. Lattice up close, a plain pole beyond 1.1 km.
- Paddehatten water tower, daughter (follows on foot, rides in the front seat, two outfits on G), player somewhat heavier.
- Release: source on GitHub, version 1 published by the workflow; the unpacked download starts.
- Engine sound measured from a written file: strongest tone 128 Hz at 3750 rpm (125 expected), no clipping. Nobody has judged it by ear.

Not checked: radio by ear, multiplayer with a second player, rain/snow/fog looks, photo mode, falling from the mast, overtaking or junction right of way (traffic does not give way at junctions, it only keeps its distance), climbing pose (the player hangs in a standing pose).

### Later on 2026-12-27
- Map area `sydsj`: 24x12 km, 1152 tiles, 0 with problems, 40,583 buildings. The game picks the largest area that is present. Memory in the drives 2.6-4.3 GB.
- Self-driven to BonBon-Land in two runs (stuck and reset twice in the first half, backed out twice in the second). Motorway: 2.6 km at the south end and 0.8 km at the north end, no reversing; the middle has not been driven. The test driver never exceeds 80 km/h, so motorway speed is untested.
- Routes may start on roads that enter from the map's edge and end on roads that leave it.
- Updater: complete run checked (found, downloaded, checksum, installed, tidied). Version 1's updater cannot install; it needs one manual download.
- Roller coasters follow mapped ground plans; heights are guessed; not rideable.

### Cars, daughter and small updates (2026-12-27, evening)
- Seven drivable models (N), traffic cars that stand still can be taken (E). Measured from standstill at full throttle for 7 s on the motorway: city car 63, estate 91, van 82, bus 53, CLA 94, sports car 96, pickup 93 km/h; all stayed upright and stopped. The bus sits at the end of its suspension travel (hard ride, not solved). Models 0-3 and 6 are simple shapes made by script. Other players in multiplayer still see a CLA.
- R puts the car in its lane on the nearest free stretch of road: 6 of 6 staged cases (roof, side, off the road) rescued and drivable afterwards. The spot where a player really got stuck is unknown; the game now logs it.
- Daughter's lines are spoken: the Danish Piper voice re-pitched with WORLD, about 250 Hz. Nobody has judged it by ear.
- Updates: checked at start, every 20 minutes and on U; the version is shown in the corner. Patches (`release/delta.py`): program 368 MB -> 12 MB, content 470 MB -> 3-10 MB. A complete patch update was run: all files identical byte for byte, and a damaged old file led to the full download of that part.
- Patches start working from version 0.3 onwards; 0.2 -> 0.3 is still a full download.

### Shared world, trains, new cars (2026-12-28)
- World server (`server/`): one Python file, checked with `test_server.py` (16 players, 40 % packet loss, restart, crash, flood). With the real game: a broken house, the player's place and the car came back after leaving and joining; a second (scripted) player was seen with name and car model. Not yet run on a real server or over the internet. Traffic and passers-by are not shared.
- Trains: 182 on a Monday, from the national timetable, on mapped tracks. Seen at Næstved station and running past a crossing with closed barriers (position logged, 125 km/h). Not checked: a train hitting a car, road traffic waiting at a barrier, all days of the timetable. Nobody can get on yet. The long platform roof at Næstved is still drawn as a closed building.
- 16 car models. All driven from the same start: 43 (bus) to 94 km/h after 7 s, all stopped upright.
- Fixed: after changing or borrowing a car while 1st gear was still selected, the new car stayed in neutral and could not move; R did not help. The car test now provokes this at every change.
- Departures are shown on screen at Næstved station.
- Kerbs: ground beside paving was up to 25 cm too low. 24 slow crossings at 8-90 degrees: none stopped by a kerb, 9 stopped by hedges or walls at narrow drives.
- Holsted Kirke has its own shape and cannot be broken; tower ladder climbed to 17 m and back by a test.
- Sidestepping (A/D) and walking or running backwards (S).
- The clock now runs on the summer day too. K switches to the real date and time.

### Police (2026-12-28)
- One patrol among the traffic; up to three when wanted. Sees up to 140 m with a free line of sight. Punishes speeding (measured after deducting 3 km/h or 3 %), hitting people or cars, wrecking houses, borrowing cars. Unseen offences are reported by somebody after 5-11 s.
- Checked with `-DkPolice` (fine, arrest, station, getting away, a real measurement: 51 after deduction at 54-55 km/h) and `-DkChases`: 9 of 9 patrols reached a parked car, in 14-41 s. A tenth was cut off by the time limit.
- Not checked: long chases of a fast moving car, chases off the road, on foot, in the dark, sound by ear. Officers do not leave the car. Fines are only counted, there is no money yet. In a shared world every player has their own police.

### Street furniture, road crew, memory (2026-12-28)
- Lamp posts, signs, signals, bollards, benches and the like give way to a car (85 to 83 km/h for a lamp post) and still stop people on foot. Trees, pylons and masts stay solid.
- The council sends an orange truck with amber light, cones and two people in orange vests; they raise what lies near the player and the rest is mended unseen. Checked with `-DkWorks`: three posts, all raised again. If the truck is hit, another one comes.
- A patrol car that is taken stays a patrol car; B switches blue lights and siren. Checked with `-DkFix`.
- Falling through the ground, two causes: rubble and the floor above pressed people through the surface where a house on a slope has a room under its floor (reproduced with `-DkHoleTest`, now 0 cm in 6 of 6), and the ground was missing for a moment when a tile was built again (63 cm before, 0 now). Whoever still ends up under the ground is put back.
- Memory leak: tile meshes made on worker threads were never freed, about 1.1 GB of main memory and as much on the graphics card per tour of eight places (`-DkTour -DkMem`). Now the number of meshes is the same after each round.
- Not shared in multiplayer: fallen posts, the road crew, blue lights of a taken patrol car.

### BonBon-Land, garden centre, seats (2026-12-28)
- `pipeline/park.py` turns the mapped track plans into rides with height, banking and a speed for every half metre, worked out from gravity, friction, lifts and brakes; `DkPark` builds and moves them. 22 rides can be ridden: 10 tracks and 12 others. Heights between the published figures are inferred.
- Checked with `-DkPark`: all 22 boarded and photographed at two points each. Two were ridden to the end: Vild-Svinet (71 km/h, 22.6 m; published 72-73 km/h, 22 m) and Hundeprutten (27 km/h). The others only at those points, not from start to finish.
- Known differences: Viktor Vandorm is 580 m on the map against 750 m published; the hardest bend of Vild-Svinet reaches about 5.5 g for a moment, more than a real one. Only the three play areas (fort, pirate tower, giant sweets) cannot be ridden. Queues are not simulated and other visitors are few.
- In a shared world every player has their own trains.
- Billigblomst: glass roofs on the mapped glasshouses, 135 plant tables outside, a shop inside.
- Father and daughter are seen sitting in boats, planes, rides and cars with clear windows. Checked with `-DkFly` for all four kinds of boat and the aeroplane, by picture..
- Fixed: an aeroplane with the wind behind it got no thrust and stood still at full throttle. Now airborne after 383 m with 8 m/s behind it (`-DkWindTo`).
- Fixed: the game crashed in about half of the shops when the shopkeeper greeted (negative number from a name hash).

### Zoo and easier flying (2026-12-28)
- Zoo at its mapped place with the mapped meadows, paths and houses: 48 animals of 16 models that walk, graze and look at the visitor. `pipeline/animals.py` sculpts them, `pipeline/zoo.py` lays out pens, `DkZoo` runs them.
- The story there is invented and is a satire: the animals run the place, and an inspector has five cases to solve. It plays on publicly reported cases without naming or showing anybody. Deaths, injuries and unproven accusations are deliberately left out.
- Checked with `-DkZoo`: all five cases, the inspector and the parade, by log and picture; 114 fps on average at 960x540. Voices were not judged by ear.
- Known limits: animals pass through each other and through people, there is no fur, visitors are missing, and in a shared world every player has their own animals.
- Aeroplane: the keys now ask for climb and bank, and a built-in pilot moves the control surfaces. It takes off by itself at speed, cannot be pulled into a stall by the keys and levels out when they are let go. The tail has contact with the ground. R puts it on the runway, facing the wind.
- Checked with `-DkFly`, also with every key held right down (`-DkNovice`): airborne after 250-271 m in still air, 135 m with 8 m/s from ahead. Lowest point of the tail 0.53 m above ground. One landing: 36 m past the threshold, sink 1.3 m/s.

### Own figure, companions for all, versions in step (2026-12-28)
- H (or the panel under O) chooses one of seven figures, height, build and who walks along: nobody, the girl, or another figure. Kept between sessions and shown to the other players; the companion of another player is moved on each computer, so it costs four bytes a packet.
- People who sit in a car are lowered until the head is under the roof.
- Start picture while the program starts and while the town loads.
- Versions: the first bytes of the greeting never change, so any two versions can tell each other that they differ. The game then either offers the update (and joins by itself afterwards) or waits for the server to be updated. It comes back by itself after a restart of the server, also when the server was down at start. Places kept by an older server are carried over.
- `server/check_sync.py` compares the packets in the game's source with those of the server and refuses a changed packet with an unchanged version number. `release.py` will not publish when it fails. Order of an update: release the game first, then the server.
- Checked with `-DkLook`: three stand-in players with different figures, a server restart in the middle (back after 5 s), a newer server, and an older server that is replaced. Not checked: two real computers, and the update itself while joined.
- Known limits: the figures are the same as among the passers-by, all of them men; clothes cannot be coloured; companions of others are not seen in cars, planes and rides.

### Players run by the computer, and where everybody is (2026-12-28)
- Five players marked "(bot)" drive between real addresses along the real roads, park, take a walk and drive on. They are there while at most one other real player is, and can be switched off under O.
- They follow the clock, not the network: the way and the place are worked out from the time and the map, so everybody with the same map version and a correct clock sees them in the same places, and the server does nothing. Each game holds them back a little for whoever is in front of them, so they can differ by some seconds.
- Maps: a dot for every other player, and an arrow at the edge towards those who are outside it. Traffic now brakes for other players and their cars.
- Checked with `-DkBots`: driving, parking, walking and maps by picture and log; with one stand-in player they stay, with three they leave. Not checked: two real computers side by side.
- Known limits: they do not talk, break nothing, do not notice being hit, and may turn round on the spot when a new trip starts the other way.

### The open world (2026-12-28)
- Since 2026-12-29 the game joins it by itself at the start. "SPIL ALENE" under O is remembered (`ServerAuto`), also from earlier versions. No answer or no room: it tries for 45 s, then leaves the player alone, because joining moves them somewhere else. The first 40 s say what others can see. Checked with a local server: first start, chosen alone, server down, server full and then free. Not checked: clicking the two buttons.
- One world for everybody. No login. The address comes from `release/server.txt` by way of version.json, so it can be moved without a new game.
- The server runs in a container of its own (`server/denmark.container`): 256 MB at most, read-only, no way to the machine's own services or the networks behind it, one open port (UDP 7787), starts again by itself. Checked from outside: about 40 ms, four players an address, back after being killed.
- Room for 16 at a time. Names are not checked for bad words; see `server/README.md` for putting somebody out.
- Newcomers begin at a random address near the middle of the town, never at their own start place, which may be home. Checked with a second client: that is so from the first packet on. The number plate a player keeps on their own computer is not sent; others see a neutral one.

### Number plates (2026-12-28, protocol 4)
- O: write a plate of up to seven letters and digits, or get one at random. A random one has I or Q among its two letters. Ordinary Danish plates never use those, and a personalised plate may not be two letters followed only by digits, so no real car can have it.
- Shown on all 16 models, front and back, also on other players' cars and those of the computer players. Traffic has none, except for the foreign one that is part of two of the models.
- A picture of one's own plate kept on the computer (`plate.png`) is only seen by oneself, on the CLA, and is never sent.
- Plates are not checked for bad words, and nothing stops somebody from writing a real one.

### Installer (2026-12-28)
- `installer/`: one file of 0.3 MB, C# for the .NET Framework that is part of Windows. Fetches the parts of the newest release, checks them, carries on after a broken connection, installs for the user only, makes shortcuts, removes everything but what it did not put there.
- The Visual C++ runtime now lies next to the game. Before, a fresh Windows could not start it. The engine's launcher is replaced by our own (`installer/launcher.cpp`), which does not ask for a runtime to be installed. Checked that the game loads the files next to it; not checked on a machine without the runtime.
- People in cars sit under the roof; before, heads stuck out through the windscreen of the CLA, and the bus driver sat in the middle of the bus.

### Police on foot (2026-12-28)
- Two officers get out when the car is near and the player is on foot or has stopped, four at most. Straight run with sliding along walls and cars, a hop over what ends below the chest, else the trail the player left (`ADkPolice::Foot`, `ADkPerson::Slide`). Seen: caught standing, caught running after 11 s, pulled out of the car (`-DkPolice -DkCops`). Not checked: long chases among gardens; no path finding, so a courtyard can stop them.
- Cars at rest stand on four wheels (spheres welded to the box); before, on the belly, 28 cm too low. Moving cars follow the paving: within a few cm in the log.

### Money and a goal (2026-12-28)
- J: parcels, taxi, bus, sightseeing flight; 13 places for sale that pay 1 % of their price a minute; owning them all is the end of the game. Fines are taken from the money, an arrest loses the job (`ADkJobs`, `pipeline/jobs.py`). Kept in the player's own settings, not on the server.
- Seen (`-DkJobs`): a parcel driven from shop to door by the test driver, taxi and bus with the car put down at the stops, the flight with the plane put down at the sights and the field, buying, refusal, income, owning everything, job lost by arrest. Not checked: how long the whole takes a person, and whether the prices are right.
- Missing: jobs together with other players, jobs by boat, more places when the map grows.

### Birds, and the world under water (2026-12-29)
- Swans, mallards, gulls, crows, pigeons, sparrows and geese passing over, in flocks near the viewer; they fly up from people and cars, and ducks come to somebody who stands still by the water (`pipeline/birds.py`, `DkBirds`). Their calls are synthesised and were not judged by ear.
- Water is up to 6 m deep instead of 2.5 (`raster.water`; finished tiles by `pipeline/deepen.py`). Real depths are not known, these follow from the distance to the shore.
- Swimming, diving with 45 s of air, eelgrass, stones, schools of fish, the surface and the boats from below; 33 things on the bottom (`pipeline/finds.py`, `DkDive`), kept in the player's own settings. Nobody drowns. The companion stays dry.
- Found on the way: triangles of steep banks were turned inside out, so one could see through them; traffic that began on a bridge began on the ground under it.
- Seen (`-DkBirds`, `-DkDive`, `-DkFinds`): every kind of bird and every thing by picture; into the water, down to the ring, air used up, out of a boat and back into it, ashore and up the bank, in rain and at night. Not checked: with the keyboard in a person's hands, and climbing out at a quay.
- Missing: other players' swimming is not in the packets, so they are seen standing upright in the water; waves, currents and splashes; sound under water.

### Autopilot (2026-12-29)
- X (gamepad: up): drives the route on the map, or straight on along the road without one. Keeps the limit and its distance, slows for bends and people, gives way at junctions and roundabouts, waits at barriers, goes round what stands still, stops for the police, gives up with a message when it cannot get on. Any driving key ends it (`DkPilot`).
- Found on the way: 13 road bridges ended in the air, since the ground under their ends is dug away for the road below: decks now go on until they meet the ground (`DkMesh.cpp`). R put a car that was on a bridge under it. Trees stood in narrow roads through woods. Traffic that had waited nine seconds drove into a standing player; now it waits at barriers and otherwise goes round.
- Seen (`-DkPilot`): 5.3 km through the town to the goal with no collision, the closed barrier, a blocked lane, a locked fence (gives up after about 40 s), the keys. Once, before the last changes, it stood still at the end of the bridge at Rampen; five later passes went well, the reason was not found. Not checked: a real keyboard and gamepad, night and rain, other vehicles than the CLA, junctions with traffic lights (it does not know red from green, and neither does the traffic).

### Mette Pan and the swing bridge (2026-12-29)
- The sand dredger Mette Pan lies at its quay, turns in the harbour basin, sails 4.8 km out, pumps sand and comes home full: a round of 90 minutes by the clock alone, so everybody sees the same without a packet (`DkShip`). Quay, basin, route and bridge come from the map (`pipeline/ships.py`). One can stand on it and sail along.
- Naestved Svingbro opens for it, both leaves, twice a round and shut to the road for a bit over three minutes. Traffic, autopilot and people on foot wait at the barriers. Bridges that turn are left out of the tiles and built by `DkShip`.
- Found on the way: water swelled up to 3 m under bridges, where the laser had met the deck; traffic could fall through a joint in a deck and drive on underneath; things under a bridge counted as being on it, for the autopilot, the traffic and collisions; a car that turned off, or drew aside for the police, drove into a player who stood in the queue; traffic kept too short a distance.
- Seen (`-DkShip`, `-DkAboard`, `-DkPilot`): every phase by picture, the player standing on the deck while it casts off and turns, the queue seven times from the north and, after the last changes, four passages from the south without a collision or a car falling through the deck. On the 5.3 km trip a minibus cut across at the exit of a roundabout and hit us once; the same roundabout went well five times afterwards. The autopilot now says so when it has been wedged in for 45 s, but that message was not seen for real. Not checked: walking about on the ship and stepping aboard with the keyboard, a player on the bridge while it turns, two games side by side, how the engine sounds.
- Invented: the timetable, the times of the bridge and the place where it pumps. The real ship fetches its sand in Smaalandsfarvandet, outside the map. No crew is shown.

### Feet in the car (2026-12-29)
- The feet of driver and passenger went through the floor of the CLA, 13 cm under the ground. The knees now come up and bend until the soles rest on the floor (`DkFeet`). Measured (`-DkSeats`): soles 26 and 31 cm over the ground, in the bus 78; seen from below with both in the car (`-DkSit`). Other figures than the usual two were not looked at.

### The world map, step 1: places anywhere on earth (2026-12-29)
- Game and pipeline work in any UTM zone (`DkGeo`, `region.py`); the two agree to 0.1 mm at 13 places from Spitsbergen to Tierra del Fuego (`-DkGeo`). `-DkOrigin=E,N` moves Unreal's zero, `-DkRegion=` and `-DkData=` choose a map, `DK_WORLD` is where the pipeline writes.
- Seen: the town with its zero 5000 km away, by day, by night and four trips with the autopilot; the square of Naestved built in zone 33 and entered; a server that hears the same place wherever the zero is.
- Found on the way: the eastern part of the map had no shadows in the sun.
- Missing: crossing from one zone to the next while playing. The landmarks with a shape of their own (`buildings.py`) are placed in zone 32 only.

### The world map, step 2: the map comes over the net (2026-12-29)
- Outside the area that comes with the game, blocks of 5 x 5 km are fetched as one drives (`DkAtlas`), checked by their sum, kept on the disk, and joined to the roads that are there. A small file with the main roads and towns of the whole map (`main.json.gz`) lets the big map, the search and the route reach beyond what has been fetched.
- `pipeline/dkgeo/atlas.py` builds the blocks from a plan (`pipeline/atlas/*.json`: which roads, how far to each side); `release/map.py` publishes them as releases of their own (`map-1`...), many blocks in a file, of which the game asks for its part.
- Seen, against a map server on the same machine: from Naestved over the edge of the old map towards Slagelse without a seam; a start far from home; no net (one stays at home and is told so); a part of a pack. Where the map ends the car is stopped.

### The world map, step 3: long bridges, tunnels, motorways (2026-12-29)
- Storebaelt has its pylons, cables and piers, Guldborgsund its tunnel with light; both from the map data, by rules that hold for other places. The autopilot has driven through the tunnel at 83 km/h without a hit.
- Special cases have a register: `pipeline/dkgeo/cases.py`, printed in `EDGE_CASES.md`. It finds them in the data by itself when a cell is built.
- Not done: movable bridges outside Naestved, toll plazas, small tunnels.
- The main roads of Denmark (E20, E45, E47, E55 and the ways from Naestved to them) are made: 513 blocks, 899 MB. Measured over all of them (`python -m dkgeo.check_decks`): 76 ends of long bridges and tunnels, all meet the ground within 1.2 m. Driven by the autopilot: Storebaelt (east bridge past the pylons, 600 m of the west bridge), Lillebaelt, the Guldborgsund and Limfjord tunnels. Seen in pictures only: Oeresund. Not looked at: the rest.
- Known: where a ramp joins the motorway before the Limfjord tunnel the autopilot was once pushed into the bank; it freed itself.

### Hedges, fences and the large map on M (2026-12-30)
- A car goes through hedges and fences: they are pressed flat, leaves and slats fly, and the car loses a little speed (50 to 47 km/h through 15 pieces). Before, they were as hard as walls. Such a blow is sent to the others like one against a house; that has not been tried with two players yet. Walls and guard rails still stand. `-DkHedge` drives through one of each.
- The map on M: Z shows all there is, the wheel is faster when zoomed out, towns have names, a click picks the town or the nearest main road. 13 ms a frame with all main roads of Denmark. The names of the big towns when zoomed all the way out need the next issue of the map.
- The map on M shows land, sea, woods, fields, towns and houses, not only roads: pictures made from the blocks (`pipeline/dkgeo/charts.py`), fetched as one looks. 16 ms a frame from a street to all of Europe. Countries that are not made yet show land, sea and borders only. `-DkMap` takes the pictures.
- Not done: a flattened hedge stands again when seen from more than 400 m.

### Reports of what is wrong (2026-12-30)
- F8 takes a picture and opens a panel: a text, up to ten photographs of the real place, save. It becomes a folder in `Saved/Rapporter` with the pictures, `rapport.txt` and `rapport.json` (place, direction, what is ahead, version). Nothing is sent. Checked by `-DkReport`, all but the window of Windows for choosing files.
- Missing: a way to send them. Photographs can show people and carry the place where they were taken, so that needs a decision first.

### Ferries and water parks (2026-12-30)
- Every car ferry of the map sails, 71 crossings in Denmark and northern Germany (`pipeline/dkgeo/ferries.py`, `DkFerry`): three sizes of ship, real length of the crossing, a ramp, a barrier, boards with minutes to the next one and a display with the next three. Drive on board, sail with it, or press Enter to be on the other side. All players see the same ship: its place comes from the clock.
- Checked in the game: Rødby to Puttgarden and back with the jump over; on board at Stubbekøbing. Not checked: the other 69, a whole crossing without the jump, two ships that meet. The timetable is a rule (a big ship about every 15 minutes), not the real one.
- The ramp starts where the road is dry and even. Heights at the ends of 138 of 142 quays suit that near the water; the other four get a long bridge along the road.
- Indoor water parks (`DkAqua`): 13 halls with a roof of glass on their real ground plan, pools, waves once an hour and four slides to ride with E. Checked in Rødby and Billund. The inside is a rule, not a copy. Missing: bathers.
- Missing: the GPS does not plan over a ferry; no other cars on board.

### Direction signs (2026-12-30)
- All of Denmark, 20,000 of them, worked out from the map (`pipeline/dkgeo/signs.py`, 40 s for the country, 400 KB): exits of motorways with number, routes and places, also 500 and 1500 m before; tables before junctions of larger roads; the sign where a town begins. They fall when hit, like lamp posts.
- How they look is a table by country (`DkSigns.cpp`, about 30 countries). Seen in the game: Danish, and German colours on Danish places. The other countries have not been looked at, and have no signs until their map is made.
- Signs of a country in several parts: `a+b+c` as its file. Tried on Schleswig-Holstein and Hamburg, read as a list, not yet seen in the game.
- Missing: signs over the road, distances (`K 12`), arrows of lanes, speed signs, signs in other alphabets checked. A sign is left out where a house would hide it. Which places are named is a rule where the map does not say it, so a sign may name another village than the real one does.
- Traffic gives way to who is in a roundabout, and backs out when two stand nose to side. Of the last four drives through the one at Roennede one still ended in a bump.

### Motorways (2026-12-30)
- Grass between the two carriageways of a road, and a guard rail of steel on posts where it is fast, open wherever anything crosses (`roads.medians`). In the map that comes with the game; the large map gets it when its cells are made again.
- The map that comes with the game is made again with the rules for roads under bridges: Ny Naestvedvej no longer jumps 5 m under the motorway at Roennede.
- Roads over the edge of that map had a hole in the network, so routes left the motorway at Roennede: `FDkNav::Mend` joins them. Whether the same happens between two cells of the large map has not been checked.
- Seen: 4.9 km from Roennede south, up to 119 km/h, 0 hits. The autopilot can still touch another car in the roundabout there and then wait for good.

### Dents (2026-12-30)
- All cars are pressed in where they are hit, and blows add up: the player's car in all 16 models, traffic, police, parked cars, and the cars of other players (`DkDent`). A headlight that is hit hard goes out. Y has the car mended for money when it stands still. `-DkDent` gives blows from all sides, a block of concrete at 50 km/h and a parked car.
- The models keep a copy in memory for it (`Content/Python/dents.py`). The first dent of the CLA costs about 40 ms once, the next ones 5-10 ms.
- Other players' dents are worked out from how their speed changed, and a mark in the state (flag 16) that says that they have any; not tried with two players yet. Not done: broken glass, doors and bumpers that come off, damage to engine and steering, dents that are still there after a restart.

### Wanted, for long journeys
- Havens: hotels, motels and motorway services (`tourism=hotel|motel`, `highway=services|rest_area` in the map data) where one can sleep. The journey goes on from there next time. The others see the car standing there, marked as away, and cannot damage it.

### One map of whole countries (begun 2026-12-30)
- Published: the way from Denmark to Barcelona, 1697 blocks, 3.4 GB, from the new address. Driven with the autopilot in pieces of 1-2 km: the German border, near Lyon, Le Perthus, into Barcelona. Not the whole way in one go.
- No more roads with a belt around them: `pipeline/dkgeo/land.py` makes whole countries (`pipeline/atlas/land.json`), in squares of 100 x 100 km that hold the data of all countries that touch them, so a border is made once, with both sides. Under construction: Denmark, then Germany, Poland and Ukraine.
- The main roads for finding the way are joined over side streets (`joined` in `atlas.py`): a third as many pieces, the same ways. Above 400,000 pieces the secondary roads are left out of the list. For all of Europe it still has to be split by place.

## Status 2026-12-30, build 23
All of Denmark is on the large map (6049 blocks with what was made on the way to Barcelona). Driven by the autopilot, 1 to 2 km each, without a collision: Storebælt (west bridge), Lillebælt, Aarhus, Aalborg south of the fjord, Esbjerg, North Zealand, Copenhagen, the border. **Not driven:** the Limfjord tunnel, the high bridge of Storebælt, the rest.
Traffic, police and road workers are put on a street at a place measured along it (`FDkEdge::Spot`), no longer on the straight line between its ends: on a long bent bridge a car could appear inside the player's.

### Masts (2026-12-30)
- Lamp mast, lattice mast, chimney and water tower have a shape each; all four seen in the game in the first map. Blocks made before today do not say which kind a mast is: there a mast without a height is a lamp mast.
- Missing: lit lamps on lamp masts at night, observation towers and bell towers of their own (now a short lattice mast and a short chimney).

## Status 2026-12-31, build 30
### Which country one is in (2026-12-31)
- `DkGeo::Land` knows the country of every place in Europe (`data/world/lands.gz`, half a megabyte, made by `pipeline/dkgeo/lands.py`); the sea belongs to the nearest one. Checked against 19 places there and 7 in the game (`-DkGeo`). Denmark, Germany, Poland and Ukraine have OpenStreetMap's exact outlines (`dkgeo.borders`), good to about 400 m in the net; the others can be some 600 m off.
- Boards at ferry quays are in the language of the country (ten languages; seen: Danish and, in Puttgarden, German). Crossing a border is greeted.
- People, police and road workers in Germany speak German with Danish underneath (`pipeline/foreign_voices.py`, 66 lines); Polish, Ukrainian and Spanish are ready with 50 to 60 lines each for when those maps come. Ukrainian was tried in Denmark with `-DkLand=ua`, Polish and Spanish not at all, and nobody who speaks them has read or heard them. In other countries people speak Danish until they get lines and a voice; French needs a man's voice with a licence that suits.
- Flags on poles are those of the country (45 of them, without arms); gardens south of the border rarely have one. On German motorways where the map has no limit the speed sign is the grey one, and the police do not mind; the autopilot keeps to the advised 130.
- Tried with blocks not yet published: from Padborg over the border on the motorway by autopilot (greeting, `A 7`, sign without limit), and on foot in Flensburg (German spoken, German flags).
- Where a larger road crosses the border stands the blue sign with the ring of stars and the country's name (outside the union the ordinary sign of a town), worked out from the exact outlines (`dkgeo.signs --outline`). Seen on the motorway at Padborg in both directions. It comes with the German signs.
- The autopilot far from home: blocks fetched there were thought an island, because nothing joined them to the first map, and the way began at the nearest main road, 300 to 600 m off. A junction that is also one of the main roads of the large map now counts as joined (`FDkNav::Add`, `AddFar`). Driven by autopilot for a minute or more with the whole of Germany: Hamburg, Berlin, Munich, Cologne (through the tunnel by the Rhine), Dresden, Kassel, Garmisch and the Harz at 819 m; Copenhagen and Aarhus as before. Memory in the big cities: 5.3 to 6.2 GB, against 5.2 in Copenhagen. Frankfurt, Leipzig, Bremen and a pass in the Black Forest too.
- **The whole of Germany is out** (2026-12-31): 21,235 blocks of 5 x 5 km with Denmark, 84 GB on the server, of which a player fetches only what is near. All roads mended as in Denmark (36,000 km of them made even, 16,900 houses parted, 53,000 places lifted out of water); 127 houses over tunnels parted; 142,000 signs at exits and junctions and 91,000 at towns. Tunnels that divide under ground (24 squares of 10 km) had ground in the tube; solved by rule, both ways of the Planie-Tunnel in Stuttgart driven. The blocks come with build 36, which leaves out the walls between the tubes.
- Missing: border posts, other speed limits for places the map says nothing about, police cars and uniforms of other countries.
### The bag, and making things
- By the well-known rules of worlds of blocks: 36 slots of 64, nine at hand, a grid of 2 x 2 in the bag and 3 x 3 at a bench, an oven (10 s a piece, coal lasts 80 s), chests, five tiers of pick, spade, axe and sickle that wear out, hardness and time as there. Left, right, shift, dragging, double click and the number keys do what one expects. No weapons, hunger or enemies. The names, pictures and all recipes beyond the basic ones are our own.
- 64 recipes, among them all 16 cars, the plane, a helicopter, three boats, a lamp for the forehead and a tool box that mends the car. The list beside the bag shows what can be made now and lays it out at a click.
- Trees give logs and fall. Clay and sand lie in the uppermost metres, then rock with coal, copper, oil shale (rubber), iron, quartz, gold and diamond, deeper and deeper, in lumps that show in the walls and are the same for everybody. A sickle takes straw from grass.
- "Frit byggeri" in the panel is the old way: every block, without end.
- The bag, ovens and chests are kept on the player's own machine (`DkBag.bin`): in the shared world others see a chest but not what is in it. Craft made by players have numbers from 2000, and are seen by others once they have been flown or sailed. A made car takes the place of one's own; the old one stays as one to borrow.
- What comes loose goes straight into the bag instead of lying on the ground. A block that the server refuses is lost from the bag.
- Run: `-DkMake`. With `-DkBoat -DkFrom=671300,6121260`: the sickle, the tool box and the three boats. A boat is put where the whole hull is afloat, no more than 7 m away, with its bow towards the most open water; small streams are too shallow or narrow for the larger ones, and one is told so. Not tried: playing from the first tree to a car by hand.
### Build 37
- The autopilot and the police: an accident while it drives is a matter for the insurance and starts no chase. Who is wanted already is driven to the side, gets the fine, and is driven on. Run with `-DkPilot -DkLaw`: lost after 40 s and on again; caught by two officers, fined and on again after 52 s. Who ran somebody over or took a car before switching it on is still arrested.
- F1 held shows the keys, by what one is doing. Seen in the car, in a plane and when digging; not seen in a boat, a helicopter and under water.
- No daylight between the pieces of tunnel walls, nobody on foot in car tunnels, and ten houses in the middle of the town with the walls they have in street pictures (Mapillary).
- **Mouths of tunnels** (2027-01-01, 283 blocks of Denmark and Germany published again): five faults at the tunnel in Bad Godesberg, each solved by rule. Driven by autopilot with no blow and no stop: Bad Godesberg twice, Berlin, Munich, Dusseldorf, Stuttgart; the motorways at Copenhagen, Aarhus and the border as before. The other mouths have the rule but have not been driven.
### Poland
- **The whole of Poland is out** (2027-01-01): 14,613 new blocks, 35,848 in all, 128 GB on the server. Roads mended as in Denmark and Germany (27,900 km made even, 7,300 decks, 4,200 houses parted, no block failed), 83 blocks with mouths of tunnels by the new rule, 49,000 signs at exits and junctions and 11,000 at towns, seven car ferries, the pictures of the map on M.
- Driven by autopilot for about a minute each: the A 12 over the Oder onto the Polish motorway 2, Warsaw, Krakow, Gdansk, Zakopane: no blow against anything that stands. A route from Frankfurt (Oder) to Poznan is 195 km. People speak Polish with Danish subtitles.
- People before the bonnet (after build 37, not yet in a build): in a bend the autopilot measured along the way only and ran into two people in Gdansk at 7 km/h. It now also looks straight ahead of the car, and nobody pauses in the street before a waiting car. Driven twice at the same corner since: it waited and hit nobody.
- Seen and not solved: switched on beside the road at the corner of a house (a square in Wroclaw), the autopilot cuts the corner, touches the wall at 11 km/h, backs once and goes on. Not looked at: the ferries of Poland.
### Real heights and roofs (begun 2027-01-01; North Rhine-Westphalia and the base map around Naestved published 2027-01-02 with v38)
- `pipeline/dkgeo/roofs.py` puts heights and roofs from the official 3D models of buildings (CityGML LoD2) into blocks that are made already. Tried on 1,753 houses in Duesseldorf: the eaves were more than 1.1 m wrong for half of them and more than 5 m for a tenth; now 90% are within 0.7 m. 85% of the houses were found in the models. This measures against the same models, so it shows that they are used rightly, not that they are right.
- Open without a login: North Rhine-Westphalia, Bavaria, Lower Saxony, Berlin, Saxony, Brandenburg; the other states are not looked at. Poland has such models for a part of the country and heights for all. Denmark has no such models, but a surface model (free, with a login).
- Churches, chapels, mosques, synagogues, palaces, castles and town halls get every face of their official model (field `mesh` of a house: corners, walls, roofs, windows where a wall has room). Seen on Cologne Cathedral. Towers that OpenStreetMap has as houses of their own inside such a shape are left out. Such houses cannot be knocked to pieces. Older games draw them as before.
- Without a model, churches outside Denmark are no longer Danish: brick in the north, stone or plaster farther south, slate or tile, and a pointed tower in place of the stepped gable. No tower on what is called a mosque or a synagogue. The materials are guessed; the pointed towers were only seen from a distance.
- Denmark: `pipeline/dkgeo/surface.py` measures eaves, ridge, pitch and kind of roof of each house out of the surface model. Tried where there is an answer, 723 houses in Duesseldorf with the 1 m laser model there: eaves half within 0.34 m and 90% within 1.0 m, pitch half within 1 degree, 97% the right kind (flat or sloped), 11 houses not measured. Measured against Danish houses only by eye so far. Village churches get the height of their own nave and tower; the place of the tower is still a guess. A tall part on a low building is not split.
- `--land` does a whole state: each block with the models that touch it. Tried on a hundred square kilometres of Cologne (100,722 houses, without shapes). `--zone 33` for the eastern states is not tried.

### Wanted after the map: strongholds and the history of a village
- A mix of digging and building as it is now and a settlement that lives by itself, for those who feel like it; whoever does not can drive about and never notice. Nothing is demanded and nothing is lost by staying away.
- First: nisser who remember (who dug in their garden, who helped, who is at odds with whom) and a chronicle of the place that everybody on the server can read. Then: a stronghold with a handful of nisser who dig, carry and build what the player marks, with trades, moods and needs. Nobody dies; they move out in anger.
- Hard parts: finding the way in dug-out passages, and who reckons for a stronghold while no player is near. Not begun.
### Nisser, and what holes do
- Nisser live in gardens and woods: about every other square of 110 m has a family of one to five. Age, sex, height (34 to 86 cm), face, beard, hair, hat, clothes, colours and what they carry are all drawn from one number, so no two are alike, and everybody sees the same ones in the same place. They walk about at home, talk (F), complain about holes and hop out of the way of cars: they are never hurt. A figure has about 35,000 triangles and is put together on a worker thread.
- Who has not chosen a name is given one of theirs, from the key that says who the player is; a button makes another. The companion's name follows from the player's, so no packet had to be changed.
- Traffic sees holes, blocks and fallen trees on the road: round them when the other lane is free, back and turn when it is not. Who does not manage falls in. The autopilot looks at the same list. Lamp posts, signs, trees, hedges and fences give way when the metre they stand on is dug up; the council puts posts up again when the hole has been filled.
- Run: `-DkNisse`, `-DkFall`. Not tried: a hole that is filled again, the autopilot at a hole, the names with other players, how the voices sound.
### Digging and building
- I takes out a spade (a pickaxe for hard blocks): left button digs, right button builds, the wheel chooses among ten kinds of blocks. The companion has a small spade and takes the piece beside when three or more are dug in a row. Everybody on the server sees holes, buildings and who is digging, and they stay.
- Run: `-DkDig` alone, `-DkDig -DkPress` (keys and mouse), a restart with the cells still there, and with a second player played by a script on a server of our own: both saw each other's cells, 118 of 118. A field takes at most 6 ms to make. Not tried: two real games at once, many hundred buildings in one place, digging inside houses or on bridges (not possible: only bare ground and roads), other cars than ours at a hole.
- Known: traffic drives over holes as if they were not there, people turn back at them. Trees, lamps and fences stay in the air when dug under. What is built where the car stands at the start pushes it aside and dents it. In a game hosted by a player on the local network everybody has holes of their own.
### The way on the map
- Over the small map and on M: kilometres left along the road, time of arrival, time left, how far we have come and how fast. The time follows the speed limits and is corrected by how it went over the last five minutes. On foot it is reckoned at walking pace.
### Roads of Denmark, after mending
- 195,244 km of road in the box of Denmark (northern Germany included) driven on paper again: 902 places with a house across (879 on service roads), 469 steps, 143 low bridges, 81 in water. Of the steps 204 and of the low bridges 96 are not on service roads or tracks: those are next.
