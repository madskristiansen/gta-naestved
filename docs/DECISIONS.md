# Architectural decisions

1. **Engine: Unreal Engine 5** (chosen by the user 2026-12-26). Disk was freed for it. The machine has 15 GB RAM
   (Epic recommends 32) and an RTX 4060 Laptop 8 GB: keep editor sessions small and C++ builds low-parallel.
2. **Semantic tiles, geometry in the engine.** The Python pipeline writes compact engine-neutral 500 m tiles (`.dkt`);
   the engine builds meshes from them. Small enough to scale to all of Denmark.
3. **Coordinates: a UTM zone and metres.** A place is zone + E, N; a tile zone + floor(E/500), floor(N/500). All of Denmark is in zone 32 (EPSG:25832), elsewhere the zone is that of the longitude, negative south of the equator. A map in one projection for the whole world would be bent; zones are true to 1 in 1000 and what was made for zone 32 stays valid. Unreal's zero (`DkGeo::Frame`) is near the start of the map in use and stays put while the game runs: measured at 5000 km, pictures, shadows, physics and frame rate are the same, once the planet of the sky follows the player and `r.Shadow.UseOctreeForCulling` is off (without that nothing beyond 10.5 km had a sun shadow, the east end of our own map included). Places in packets still count from one fixed point; that must change before two players can be far away.
4. **No GDAL/PostGIS yet**: PROJ (pyproj), shapely and numpy cover the current needs without a server or native install.
5. **Roads are flattened into the terrain**, and terrain is lowered under hard surfaces so it cannot poke through.


## Added 2026-12-26
- Compiler: Unreal 5.9 rejects MSVC 14.43, so a portable 14.44 in `tools/sdks` is used through `UE_SDKS_ROOT` (set in `build.bat`).
- Shader compilation is limited to 3 workers; 9 ran the 15 GB PC out of memory.
- Light: screen-space GI and cascaded shadow maps. Lumen needs ray tracing data that runtime-built meshes lack without hardware ray tracing.
- Bridges: decks run bank to bank, ways below keep an even grade, ground is cut clear of the deck (`raster.clear_bridges`). The elevation data leaves humps there.
- Street furniture is kept out of carriageways (`build._clear_roads`): inferred posts are dropped, mapped ones move to the kerb. Bollards and gates stay.
- Routes start and end on the connected part of the road network (`FDkNav::bMain`).

## Added 2026-12-29: the world map
- **The large map is static files, not a map server.** A block is made once and is the same for all; the server of the shared world only knows players and changes. Files cost nothing to serve and are kept by the player. `release/atlas.json` on the main branch says where every block is, so new territory needs no new game.
- **Main roads first.** A full country at 1:1 is some tens of gigabytes; a belt of 750 m along the main roads with a coarse view to 4.5 km beyond it is well under one. More roads are added to the same plan.
- **Special cases are solved by rule, not by place** (`cases.py`), and what a rule makes may look different from country to country and from structure to structure (`style`).
- **All of Europe lies on one sheet, zone 32.** The projection stays exact far outside its six degrees; only the scale drifts: 0.4 % too long at Barcelona, 2 to 4 % at the far edges (Lisbon, Istanbul, Moscow). Nobody can feel that at the wheel, and in return there is no border between zones anywhere in Europe. Other continents need sheets of their own.
- **Europe grows road by road.** The through roads first, country after country, each published when it is made; the rest of the roads are added to the same blocks later.

## The large map is handed out by a server of our own (2026-12-30)
All of Denmark is about 11 GB, and more countries follow: too much for GitHub releases, where the first map is. `release/host.py` puts every block into a folder as a file of its own, under an address made from its checksum. A web server hands them out, read only, and keeps what has been asked for. The list of blocks (`release/atlas.json`) stays in git and is read over https, and the game throws away a block whose checksum is not the one in the list, so plain http is enough for the blocks. Published versions of the game follow the list to the new address without an update. If the server is away, new areas do not come; what has been fetched stays on the player's disk.
- Updates (2026-12-30): the last step moves the new files into place instead of copying them. Copying half a gigabyte took 40 seconds on a busy disk, and an update that was stopped in the middle left a game with content of two versions, which quit at once. `Update/going.txt` says that the files are checked and being put in place; the launcher finishes such an update before it starts the game.

## The map on M is made of pictures (2026-12-30)
It showed roads only. The game knows woods, fields and houses just for the few kilometres around the player, so the rest has to be drawn beforehand: `pipeline/dkgeo/charts.py` makes pictures from the finished blocks, at five levels from 5 m to 2.5 km a point. They are served from the same place as the blocks, about 60 KB for each 5 x 5 km, and the game fetches only what is looked at, when it is looked at. The list names just the coarsest picture; each picture holds the checksums of the finer ones in it, so the list does not grow and everything can still be checked. Roads, names, the route and people are drawn by the game on top. Outside what is made, land and sea come from Natural Earth.

## Direction signs are not part of the blocks (2026-12-30)
A sign 1500 m before an exit must know what lies beyond the edge of a cell, and thousands of blocks would have to be made again for every better rule. So the signs of a country are made in one go, in files of 50 x 50 km that the list names (`signs`). The files say only what a sign says and where; the look is in the game, so a country can be given its own without touching the map. They lie in `release/signs` for now.

## Ferries and water parks lie in the files of the signs (2026-12-30)
They too cross the edges of the blocks and are few. An older game reads the signs and passes over the rest, so the files can be published before the game. A ferry's place is worked out from the common clock, so nothing is sent between the players. A car on board is held to the deck while the ship moves: wheels that roll on a moving ship end in the sea.

## Roads are mended in the finished blocks (2026-12-31)
`pipeline/dkgeo/check_roads.py` drives every road for cars in the blocks on paper and counts what stops a car: steps, low bridges, water, houses, fences and hedges. `pipeline/dkgeo/mend.py` changes heights, decks and what stands across, block by block, with a margin so that neighbours agree at the seam. It is a step after the build and not a part of it: a country takes a day to build and a couple of hours to mend, and a better rule can be used on what is already made. Every country goes through both before it is published.

## The inside of a ferry is only made when one is near (2026-12-31)
Walls, stairs and windows belong to the ship; tables, goods and people are made when the player comes near and taken away again. He is carried with the ship by the game itself and not by the physics engine, which blurred him and left him behind in a jump. Nothing of it is sent between the games.

## Holes and buildings are cells of one metre, and the ground stays smooth until it is touched (2026-12-31)
A world of cubes would have thrown away the elevation model. So only what somebody has changed is kept: a list of cells (metres east, north and up) and what is in them now, 0 for dug, 1 to 15 for a kind of block, 255 for as it was. The top cell of a column lies so that the first hole is half a metre to one and a half deep. A field of 20 x 20 m round somebody with a spade is taken out of the mesh of the tile and drawn by `DkDig` in pieces of 1 m, paving and all, because a tile takes a second to make again and a hole should be there at once.
The server keeps the cells in its database on the disk (SQLite: one writer, one file) and numbers the changes in each square of 64 x 64 m. It tells each game what came after the number it has, within 256 m, and the game answers with the new number. Only what is in use lies in memory (two million cells: 57 MB, 112 MB on the disk); changes are on the disk within two seconds. The limit is the disk (`--room`, half a GB by default, some nine million cells; seven daily copies come on top). So a lost packet costs nothing, and one who comes a year later sees the same. Within reach only, 40 at once and then 8 a second, 40000 a day from one address. Alone, the cells lie in a file on the player's own machine; the two worlds are not mixed. `denmark_server.py --forget MARK` undoes what one player did.

## Making things follows known rules, and stays on the player's machine (2026-12-31)
People know how a bench of 3 x 3 works, so the rules of time, stacks, tools and clicks are the known ones; pictures are painted by formula at the start, so nothing is taken from another game. What the earth holds is worked out from the place (`FDkBag::Earth`), so everybody finds the same ore and nothing has to be sent. The block kinds 11 to 15 were free in the packets and craft numbers up to 4095 were allowed by the server, so benches, chests and helicopters reach others without a new version of the server; old games see a plane where a helicopter flies. The server does not check that somebody really had the block they put down. Contents of chests would need a packet of their own, and somebody to decide whose they are.

## The country of a place is looked up in a net of degrees (2026-12-31)
Language, boards and rules of the road depend on the country. Asking the blocks of the map would only work where they are loaded, and polygons are slow and awkward at sea. A net of 0.0025 degrees with runs per row is small, quick, the same in every zone, and can cover the earth by giving `lands.py` a larger box. The borders are Natural Earth's in the German view, where Crimea is Ukrainian. What people say is written in their own language with Danish underneath, because all text in the game can be read by a Dane.
