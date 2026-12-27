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
