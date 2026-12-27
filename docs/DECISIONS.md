# Architectural decisions

1. **Engine: Unreal Engine 5** (chosen by the user 2026-12-26). Disk was freed for it. The machine has 15 GB RAM
   (Epic recommends 32) and an RTX 4060 Laptop 8 GB: keep editor sessions small and C++ builds low-parallel.
2. **Semantic tiles, geometry in the engine.** The Python pipeline writes compact engine-neutral 500 m tiles (`.dkt`);
   the engine builds meshes from them. Small enough to scale to all of Denmark.
3. **Authoritative coordinates: EPSG:25832** (ETRS89 / UTM 32N), metres. Tile id = floor(E/500)_floor(N/500).
4. **No GDAL/PostGIS yet**: PROJ (pyproj), shapely and numpy cover the current needs without a server or native install.
5. **Roads are flattened into the terrain**, and terrain is lowered under hard surfaces so it cannot poke through.


## Added 2026-12-26
- Compiler: Unreal 5.9 rejects MSVC 14.43, so a portable 14.44 in `tools/sdks` is used through `UE_SDKS_ROOT` (set in `build.bat`).
- Shader compilation is limited to 3 workers; 9 ran the 15 GB PC out of memory.
- Light: screen-space GI and cascaded shadow maps. Lumen needs ray tracing data that runtime-built meshes lack without hardware ray tracing.
- Bridges: decks run bank to bank, ways below keep an even grade, ground is cut clear of the deck (`raster.clear_bridges`). The elevation data leaves humps there.
- Street furniture is kept out of carriageways (`build._clear_roads`): inferred posts are dropped, mapped ones move to the kerb. Bollards and gates stay.
- Routes start and end on the connected part of the road network (`FDkNav::bMain`).
