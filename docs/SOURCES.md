# Geographical sources and asset licences

| Source | Used for | Licence | Attribution |
|---|---|---|---|
| DHM/Terræn 0.4 m LiDAR, Klimadatastyrelsen, via Mapterhorn z16 tiles | Terrain | CC BY 4.0 | "Klimadatastyrelsen, Danmarks Højdemodel – Terræn"; © Mapterhorn |
| OpenStreetMap, extract of Denmark from https://download.geofabrik.de | The large map (`atlas.py`): roads, bridges, tunnels, buildings, land use | ODbL 1.0 | © OpenStreetMap contributors; the extract by Geofabrik GmbH |
| Natural Earth 1:10m land, lakes and borders, https://www.naturalearthdata.com | The map on M where no blocks are made yet, and the borders of countries on it, and which country a place is in (admin 0, German view) | Public domain | Made with Natural Earth. Coarse: small islands and narrow waters are missing until a country is made |
| OpenStreetMap via Overpass | Roads, footprints, land use, water, trees, addresses, rail | ODbL 1.0 | © OpenStreetMap contributors |
| ambientCG | PBR textures (assets_src/tex) | CC0 1.0 | none required |
| Khronos glTF "Car Concept" | Player car (candidate) | CC BY 4.0 | see assets_src/car/LICENSE.md; excludes logos |
| Microsoft Rocketbox | Player and passers-by (Male_Adult 02, 03, 05, 08, 12, 13, 14) and their movements | MIT | see assets_src/licenses |
| Piper voice da_DK-talesyntese-medium | Speech of passers-by and the daughter, generated locally by `pipeline/npc_voices.py` and `pipeline/girl_voices.py` (re-pitched with WORLD, BSD licence, tool only) | Training data CC0 (Språkbanken, Nasjonalbiblioteket); model card in tools/voice | none required |
| Piper voice de_DE-thorsten-medium, https://github.com/thorstenMueller/Thorsten-Voice | Speech of people in Germany, generated locally by `pipeline/foreign_voices.py` | Training data CC0 | none required |
| Piper voices pl_PL-darkman-medium, uk_UA-ukrainian_tts-medium (speaker mykyta) and es_ES-davefx-medium, https://github.com/OHF-Voice/voice-datasets | Speech of people in Poland, Ukraine and Spain, same script | Training data CC0 | none required |
| Mapillary street pictures, https://www.mapillary.com (123 panoramas from 2024 in the middle of Næstved) | The kind of wall of ten houses, read off the pictures and kept in `pipeline/dkgeo/seen.json`; no picture is in the game or here | CC BY-SA 4.0 | © Mapillary contributors |
| Wikimedia Commons photos of Næstved (111) | Reference for colours and façade details only; no picture is in the game | CC BY / CC BY-SA, a few public domain or "Attribution" | author and licence of each in data/photos/commons.json |
| "Mercedes Benz CLA" by RADMATTER12 (Sketchfab) | The player car: split into body, glass and wheel, repainted silver, Danish number plate added (`pipeline/cla_build.py`). Changed versions of the model must keep this licence and credit | CC BY-SA 4.0 | assets_src/licenses/CLA-LICENSE.txt |
| OpenStreetMap (same extract, `pipeline/sites.py`) | Runway, hangars, piers, moorings, 173 shops (name, kind, building) | ODbL 1.0 | © OpenStreetMap contributors. Boat positions, shop doors and all shop interiors are inferred, not real |
| Open-Meteo (api.open-meteo.com) | The weather right now; asked at start and every 15 minutes with the town's position only | CC BY 4.0, free for non-commercial use | "Weather data by Open-Meteo.com" |
| Own models by script (`pipeline/craft_build.py`) | Aeroplane, boats, hangar, wind sock, rain and snow | own work | none |

Not used: orthophoto, BBR and cadastre of Dataforsyningen/Datafordeler. The surface model is, see the last section; whoever wants to fetch it needs a login of their own.
Consequence: building heights, ages, materials and garden plot lines are mostly **inferred**; every building
carries `src.height` / `src.style` and every line/prop `s` / `src` = `osm` or `inferred`.


## Unreal Engine content (Epic Games, Unreal Engine EULA; use only inside Unreal projects)
- `Content/Vehicles/SportsCar`, `Content/Vehicles/PhysicsMaterials`, `Content/Characters/Mannequins`: copied from the engine templates.
- Engine cloud material and Roboto font (Apache License 2.0; also the letters on the number plates, `pipeline/plate_glyphs.py`).

Google Street View is not used: its terms do not allow its pictures to be copied into other works.

## Added later (radio, landmarks, daughter)
- **Radio music**: 12 pieces by Kevin MacLeod, incompetech.com, licensed under Creative Commons: By Attribution 4.0 (https://creativecommons.org/licenses/by/4.0/). Changed: evened loudness, 32 kHz. Titles: Meanwhile in Bavaria, Ultra Polka, Bushwick Tarantella, Bama Country, Disco con Tutti, Funky Chunk, Disco Medusae, Electro Cabello, Bossa Antigua, Casa Bossa Nova, Cold Funk, Disco Lounge.
- **Engine, tyre and wind sound**: calculated in the game (DkSound.cpp), no recordings.
- **Daughter**: Microsoft Rocketbox Female_Child_01 (MIT), clothes repainted by `pipeline/girl_make.py`; hair, hairband and skirt are own models.
- **Transmitter mast**: position OSM node 1273704571; height 220.1 m from Wikipedia, "List of tallest structures in Denmark". Colours, guys, ladder, platforms and lights are inferred.
- **Paddehatten water tower**: outline and height 33.5 m from OSM way 325152683, confirmed by historiskatlas.dk. Own model, proportions judged by eye from a published photograph; no photograph is included.
- **Traffic**: own vehicle models without brand; numbers and routes are invented, speed limits and lanes from OSM.
- **Car models** (`pipeline/cars_build.py`; changed: turned, scaled, wheels separated, paint made recolourable), all CC BY 4.0 from Sketchfab: "Generic passenger car pack" by comrade1280 (https://sketchfab.com/3d-models/generic-passenger-car-pack-20f9af9b8a404d5cb022ac6fe87f21f5); "low-poly Škoda Octavia RS 2020" (https://sketchfab.com/3d-models/low-poly-skoda-octavia-rs-2020-d567807ce57e415ba9a1ffdf07e0cf5b) and "low-poly Volkswagen Passat B8" (https://sketchfab.com/3d-models/low-poly-volkswagen-passat-b8-de203c04b4da40c8beb9a460ffe3eb7e) by DU1701; "Generic Town Bus" by own.guest (https://sketchfab.com/3d-models/generic-town-bus-14fe03d792914d51b6c6250b393c44fd).
- **Trains**: times, train numbers and destinations from the national timetable, Rejseplanen (https://www.rejseplanen.info/labs/GTFS.zip, fetched 2026-12-28, covers 2026-12-23 to 2027-03-25; outside that the same weekday is used). Tracks, stations and crossings from OSM. Which platform, how long the trains are and that all are the three-car diesel type are guesses. Freight trains are missing. Train and barriers are own models.
- **Holsted Kirke**: own model after published photographs (none included) and the OSM outline. The ladder on the tower is invented.
- **Police**: place and name of the station from OpenStreetMap (ODbL); which wall carries the sign and where the patrol cars stand is assumed. Speeding fines: rates for 2026 as printed by FDM (https://fdm.dk/alt-om-biler/love-regler/boeder-afgifter/boedetakst-koere-staerkt-bil, read 2026-12-28) for limits of 50, 80, 110 and 130; other limits use the same percentages, which is an approximation. Not compared with the police's own list. The markings on the cars are drawn from scratch; photographs on Wikimedia Commons were only looked at, none is included. The siren is calculated, not recorded, and is not a copy of the real one.
- **BonBon-Land**: plans of tracks, paths, buildings and lakes from OpenStreetMap (ODbL). Heights, lengths, speeds and height limits as published by the park (https://www.bonbonland.dk/en/forlystelser/vildsvinet and the pages of hundeprutten, svend-svingarm, klaptorsken), Wikipedia (https://en.wikipedia.org/wiki/BonBon-Land, https://da.wikipedia.org/wiki/BonBon-Land, https://en.wikipedia.org/wiki/Vild-Svinet) and Coasterpedia (https://coasterpedia.net/wiki/BonBon-Land and its pages on Vild-Svinet, Viktor Vandorm and Cobratårnet); swing of Svend Svingarm also from https://www.dr.dk/nyheder/indland/svend-svingarm-og-cobrataarnet-saetter-action-paa-naturfag-folkeskoleelever-i-skole-i-bonbon-land. The rest of the height profiles is inferred. All shapes are own drawings; logo, figures and photographs of the park are not used. Not connected with or approved by the park.
- **Billigblomst**: outline from OpenStreetMap; roof shape, tables and interior are inferred.
- **Zoo**: outline, meadows, paths and houses from OpenStreetMap (ODbL). Kinds of animals partly from https://da.wikipedia.org/wiki/ZOOPARK (tigers, lynx, camels, kangaroos, alpacas, rheas, monkeys, coatis, farm animals); goats, pigs and the skunk are added. Which animal lives in which meadow is assumed. Background read, not quoted in the game: https://www.dr.dk/nyheder/indland/zoo-faar-boede-i-klappetigersag and https://www.tv2east.dk/naestved/ejer-doemt-flere-kilo-skunk-laa-gemt-i-dyrepark . Everything that happens there in the game is invented. Not connected with or approved by the zoo.
- **Animals**: own models (`pipeline/animals.py`), proportions judged by eye. Their voices: the same CC0 Danish voice, altered (`pipeline/zoo_voices.py`).
- **Birds and the things on the bottom**: own models (`pipeline/birds.py`, `DkDive.cpp`), calls synthesised by the same script. What lies in the water, and how deep it is, is invented.
- **Mette Pan and Næstved Svingbro**: own models (`DkShip.cpp`), drawn after photographs that are not in the game or here. Facts: https://www.naestved-sten-grus.dk/om-os/, https://www.vesselfinder.com/vessels/details/6414447, https://ing.dk/artikel/sving-eller-klap-over-naestved-kanal, https://da.wikipedia.org/wiki/Vestre_Ringvej_(N%C3%A6stved). Quay, water and bridge from OpenStreetMap (ODbL) and the elevation model.
- **Start picture**: made with an image generator by the project's owner; title added by `pipeline/make_splash.py`. Its houses, church and car are not real ones.
- **The code of this repository**: MIT, see `LICENSE`. It does not cover the models, sounds and map data above, which keep their own licences.
- **Ferries and water parks**: lines, names, times of crossing and ground plans from OpenStreetMap (ODbL). Ships and slides are drawn by the code. What a large ferry has on board (restaurant, café, shop, children's corner, sun deck) follows what the operator of the crossing Rødby-Puttgarden tells about its ships (https://www.scandlines.com/on-the-ferry/); plans, dishes and prices are invented.
- **Direction signs**: what they say from OpenStreetMap (ODbL); where the map does not say it, the nearest towns by road. Danish rules: BEK 426 of 2023, https://www.retsinformation.dk/eli/lta/2023/426. Colours by country: https://en.wikipedia.org/wiki/Comparison_of_European_road_signs. Lettering is Roboto, not the real alphabets.

## Official 3D models of buildings (CityGML LoD2), for heights, roofs and shapes; changed by us
In the published map: North Rhine-Westphalia, and the surroundings of Naestved. The others are being fetched.
- **North Rhine-Westphalia**: Geobasis NRW, https://www.opengeodata.nrw.de/produkte/geobasis/3dg/lod2_gml/, Datenlizenz Deutschland Zero 2.0 (https://www.govdata.de/dl-de/zero-2-0 and https://www.bezreg-koeln.nrw.de/system/files/media/document/file/lizenzbedingungen_geobasis_nrw.pdf).
- **Bavaria**: Datenquelle: Bayerische Vermessungsverwaltung - www.geodaten.bayern.de (Daten veraendert), CC BY 4.0.
- **Lower Saxony**: GeoBasis-DE/LGLN (2027), CC BY 4.0, changed.
- **Denmark**: Danmarks Højdemodel - Overflade, Klimadatastyrelsen, through datafordeler.dk, CC BY 4.0; only heights of houses derived from it are in the map.
- **Berlin** (Geoportal Berlin, Datenlizenz Deutschland Zero 2.0), **Rhineland-Palatinate** (GeoBasis-DE / LVermGeoRP, dl-de/by-2-0, www.lvermgeo.rlp.de, changed), **Brandenburg** (GeoBasis-DE/LGB, dl-de/by-2-0, changed).
