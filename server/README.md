# World server

Keeps one shared, lasting world: broken houses, where players and their cars were, and moved aircraft and boats. One Python file, no packages to install (Python 3.9 or newer). Room for 16 players.

    cd server
    echo "DENMARK_CODE=choose-something-long" > .env
    docker compose up -d --build

Or with systemd: see `denmark.service`. With Podman: `denmark.container` and `denmark.network` (with ufw also `ufw route allow proto udp to 10.89.77.0/24 port 7787`). Or by hand: `DENMARK_CODE=... python denmark_server.py --port 7787 --data world`.

In the game: press O, type the address (`host` or `host:port`) and the access code, and choose to join. The game reconnects by itself and puts you back where you were.

## What has to be open
Only **UDP 7787**, and only to those who play.
- Same house: nothing in the router.
- A few friends: a VPN such as Tailscale or WireGuard, nothing in the router. Recommended.
- Everybody: forward UDP 7787 to the server, and keep the machine apart from the rest of the network. See below.

The access code itself is never sent, but the traffic is not encrypted: others on the way can see player names and positions. The server never connects to anything itself.

## Open to everybody
Put this in `.env` instead of an access code: `DENMARK_ARGS=--open --rebuild 14`. Nobody registers and no e-mail is asked for: the game makes a random secret for each installation, and that is what brings a player's place and car back. The server keeps only a hash of it, the chosen name and the last position, and drops them after 90 days without a visit.
- One address: 4 players at a time (`--per-ip`), 20 joins a minute, 20 new players an hour, 5000 blows a day. Blows count only within 100 m of the player.
- Put somebody out: write their mark from the log (or an address) on a line in `ban.txt` in the data folder. It works within 10 seconds. A new installation gives a new mark, so a determined person needs an address ban too.
- Undo what they broke: stop the server, run it once with `--data ... --forget MARK`, start it again.
- Not done: names are not checked for bad words, and movement is not checked for cheating.

## Updating
Publish the new game first, then update the server: `git pull && docker compose up -d --build`. Players are told that the server restarts and come back by themselves. A game with another version number (`PROTO`) is told so: an older one offers its player the update, a newer one waits for the server. When a packet changes, raise `PROTO` in `DkNet.cpp` and `denmark_server.py`, extend `GREW` if a player's state got longer, and run `python check_sync.py --accept`; releases are refused until both sides agree.

## Data
`world.db` (SQLite) plus one copy a day for a week, in the data folder. Written every 10 seconds, so a power cut costs at most that. `--rebuild 30` mends houses broken more than 30 days ago, at start and at five in the morning. `python test_server.py` runs the checks.
Traffic and passers-by are each player's own. Trains follow the clock and are the same for everybody.
