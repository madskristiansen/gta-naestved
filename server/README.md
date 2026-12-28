# World server

Keeps one shared, lasting world: broken houses, where players and their cars were, and moved aircraft and boats. One Python file, no packages to install (Python 3.9 or newer). Room for 16 players.

    cd server
    echo "DENMARK_CODE=choose-something-long" > .env
    docker compose up -d --build

Or with systemd: see `denmark.service`. Or by hand: `DENMARK_CODE=... python denmark_server.py --port 7787 --data world`.

In the game: press O, type the address (`host` or `host:port`) and the access code, and choose to join. The game reconnects by itself and puts you back where you were.

## What has to be open
Only **UDP 7787**, and only to those who play.
- Same house: nothing in the router.
- A few friends: a VPN such as Tailscale or WireGuard, nothing in the router. Recommended.
- Everybody: forward UDP 7787 to the server. Use a long access code, and keep the machine apart from the rest of the network.

The access code itself is never sent, but the traffic is not encrypted: others on the way can see player names and positions. The server never connects to anything itself.

## Data
`world.db` (SQLite) plus one copy a day for a week, in the data folder. Written every 10 seconds, so a power cut costs at most that. `--rebuild 30` mends houses broken more than 30 days ago. `python test_server.py` runs the checks.
Traffic and passers-by are each player's own. Trains follow the clock and are the same for everybody.
