# Denmark – Næstved and surroundings
A driveable, walkable, flyable 1:1 copy of 24 × 12 km around Næstved, from the fjord to the Sydmotorvejen motorway, generated from open map data and rendered in Unreal Engine 5.9. In-game text is Danish.

![The player's car in front of Holsted Kirke, the radio mast behind](docs/pics/bil.jpg)

## Play
1. Get **[Denmark-installer.exe](../../releases/latest/download/Denmark-installer.exe)** and start it. It fetches the game (about 850 MB), makes shortcuts and can remove it all again. No administrator rights needed.
2. Windows may warn, because the program is not signed: choose *More info*, then *Run anyway*.
3. In the game press **O**, then **SPIL MED ALLE**, to join the world that is open to everybody.

Needs Windows 10 or 11, a graphics card with DirectX 12 ray tracing, and preferably 16 GB memory. The game shows blood. Without the installer: unpack [Denmark-full.zip](../../releases/latest/download/Denmark-full.zip) and start `Denmark.exe`. The game says when there is a newer version and installs it if you like.

## Places
| | |
|---|---|
| ![](docs/pics/vandtaarn.jpg) **Paddehatten**, the water tower | ![](docs/pics/radiotaarn.jpg) **Næstvedsenderen**, 220 m, with a ladder you can climb |
| ![](docs/pics/kirke.jpg) **Holsted Kirke** by the shops | ![](docs/pics/by.jpg) **The old town**, every building from the map |
| ![](docs/pics/bonbon.jpg) **BonBon-Land**, with rides that run | ![](docs/pics/bonbon2.jpg) The roller coasters from above |
| ![](docs/pics/flyveplads.jpg) **The airfield**: take a plane | ![](docs/pics/havn.jpg) **The harbours**: take a boat |

Pictures are from the game itself.

## Take part
Everybody may, also with an AI agent: fork, let your agent read [AGENTS.md](AGENTS.md), and send a pull request. Compiling does not require the models or the Unreal editor's content. See [CONTRIBUTING.md](CONTRIBUTING.md).

## What is in this repository
- `dev/dev.py` fetches, compiles, photographs and tests the game
- `pipeline/` turns OpenStreetMap and the Danish elevation model into 500 m map squares
- `game/Denmark/Source/` the game, C++
- `server/` the server for the shared world, one Python file
- `installer/` the installer and the small program that starts the game
- `release/release.py` publishes a build
- `docs/` sources and licences, decisions, status

Models, textures and engine content are not in this repository; `docs/SOURCES.md` lists where they come from and under which licence.

Not affiliated with or endorsed by any brand, shop or game series.
