# Denmark – Næstved and surroundings
[Dansk, og meget større](README.md)

Somebody asked what GTA would be like in Næstved. This is what it would be like.

24 × 12 km of southern Zealand in 1:1, from the fjord to the motorway, made from public map data and Unreal Engine 5.9. You can drive in it, walk in it, fly over it, and wait for a train in it. The game speaks Danish, and the locals speak it the way they do out there.

![A car in front of Holsted Kirke](docs/pics/bil.jpg)
*A silver Mercedes by a church. It does not get more Næstved than this, until it does.*

## Play
1. Get **[Denmark-installer.exe](../../releases/latest/download/Denmark-installer.exe)** and start it. It fetches about 850 MB of Næstved, which is most of it.
2. Windows will say it does not know who made this. Fair enough. *More info*, then *Run anyway*.
3. Play. You share the town with whoever else is there, from the start; press **O**, then **SPIL ALENE**, if you would rather not. If nobody is there, the computer sends some people.

You need Windows 10 or 11, a graphics card with DirectX 12 ray tracing, and preferably 16 GB memory. There is blood if you drive like that. No installer, please? Unpack [Denmark-full.zip](../../releases/latest/download/Denmark-full.zip) and start `Denmark.exe`.

## The sights
| | |
|---|---|
| ![The water tower](docs/pics/vandtaarn.jpg) **The water tower.** Known as the Toadstool. Holds water. | ![The radio mast](docs/pics/radiotaarn.jpg) **The radio mast.** 220 metres, and there is a ladder. You know what to do. |
| ![Holsted Kirke](docs/pics/kirke.jpg) **Holsted Kirke.** Handy for the shops. | ![The old town](docs/pics/by.jpg) **The old town.** Every roof is where the map says it is. |
| ![BonBon-Land](docs/pics/bonbon.jpg) **BonBon-Land.** No queue. | ![BonBon-Land from above](docs/pics/bonbon2.jpg) **BonBon-Land again,** from where you end up if you take the plane. |
| ![The airfield](docs/pics/flyveplads.jpg) **The airfield.** Take a plane. | ![The harbour](docs/pics/havn.jpg) **The harbour.** Take a boat. |
| ![The swans](docs/pics/svaner.jpg) **The swans.** They were here first. | ![Under water](docs/pics/bund.jpg) **The other side of the harbour.** Bring air. |

## Things that happen
- Knock over a lamp post, and two people from the council turn up in orange vests and put it back.
- Mette Pan, the local sand dredger, goes out for sand every hour and a half. The swing bridge opens for her and you wait, as one does.
- The trains follow the real timetable. This includes when there isn't one.
- There is a goal now: earn money (parcels, taxi, bus, sightseeing flights) and buy the town, one place at a time. The churches are not for sale. We asked.
- The police fine you at the official rates. You may also make a run for it. They will get out and run too. Somebody will ring them about you.
- The weather is the weather outside. Sorry.
- You can drive through a house. The bricks have opinions about it.
- You can jump in. There are 33 things on the bottom; one of them is a ring, and most of the others are bottles.
- There are birds now. Several people had noticed that there were none.
- The zoo is run by the animals now. Nobody has complained.

## Take part
Everybody may, and so may their agents: fork, let it read [AGENTS.md](AGENTS.md), send a pull request. Your village is missing? The map data is out there. More in [CONTRIBUTING.md](CONTRIBUTING.md).

## What is in the box
- `dev/dev.py` fetches, compiles, photographs and tests the game
- `pipeline/` turns OpenStreetMap and the Danish elevation model into 500 m squares of Denmark
- `game/Denmark/Source/` the game, C++
- `server/` the shared world, one Python file
- `installer/` and `release/` get it to people
- `docs/` sources and licences, decisions, status

The code is [MIT](LICENSE): take it, use it, pass it on. Models, textures and sounds are not here; [docs/SOURCES.md](docs/SOURCES.md) says who made them and under which licence. They deserve the credit.

Not affiliated with any brand, shop, amusement park, council or game series. The pictures are from the game. The commit messages are like that on purpose.
