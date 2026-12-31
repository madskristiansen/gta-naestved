"""The shared, persistent world: passes players' movements on to each other and remembers broken houses, holes and buildings, players, their cars and moved planes and boats.
python denmark_server.py [--port 7787] [--data ./world] [--players 16]     Access code: environment variable DENMARK_CODE (or DENMARK_CODE_FILE). Python 3.9+, no packages.
Everything from outside is checked for size, numbers and rate before use. Protocol: game/Denmark/Source/Denmark/DkNet.cpp"""
import argparse, hashlib, hmac, math, os, secrets, signal, socket, sqlite3, struct, sys, threading, time
from pathlib import Path
MAGIC = 0x584E4B44; PROTO = 5   # MAGIC, the header, JOIN's first two bytes, TOKEN and OLD never change; PROTO goes up when anything else does (check_sync.py)
JOIN, TOKEN, WELCOME, STATE, HIT, AIR, BYE, NAME, FULL, SAVED, THING, ACK, DENY, OLD, DIG, LAND, HAVE = range(1, 18)
HEAD = struct.Struct("<IBBI"); ST = struct.Struct("<BBBh3f3f3ff3f3ff3f3f3f4B4B8s"); HT = struct.Struct("<I9f4f"); CR = struct.Struct("<h6f"); CE = struct.Struct("<iihBB"); LA = struct.Struct("<iiI"); GHOST0, GHOSTS, AWAY = 17, 24, 8; CHUNK, KINDS, NATURE = 64, 16, 255   # a cell of 1 m: east, north, height, what is in it now (0 nothing, 255 as it was from the start), spare
PLATE = "ABCDEFGHIJKLMNOPQRSTUVWXYZ\u00c6\u00d8\u00c50123456789".encode("latin-1"); GREW = {113: b"\xff\x32\x37\x01", 117: bytes(8)}   # what a state kept by an older version (its length) lacks at the end
def grown(b):
    """A place from an older version of the server, in today's form."""
    while len(b) in GREW: b += GREW[len(b)]
    return b
fine = lambda v, lim: all(math.isfinite(x) and abs(x) <= lim for x in v)
def state(b):
    """The unpacked state when it is believable, else None. 0-3 kind flags crafttype craft, 4 car, 7 turn, 10 speed, 13 steer, 14 person, 17 speed, 20 yaw, 21 craft, 24 turn, 27 speed, 30 model, 31 colour, 34 body, 35 height, 36 belly, 37 companion"""
    if len(b) != ST.size: return None
    s = ST.unpack(b); ok = s[0] < 3 and s[2] < 4 and s[30] < 32 and (s[34] < 7 or s[34] == 255) and s[35] < 101 and s[36] < 101 and s[37] & 127 < 9 and s[38][7] == 0 and all(c in PLATE for c in s[38].rstrip(b"\0")) and fine(s[4:7] + s[14:17] + s[21:24], 4e8) and fine(s[7:10] + s[24:27] + s[20:21], 720) and fine(s[10:13] + s[17:20] + s[27:30][:0] + s[27:30], 3e4) and fine(s[13:14], 90)
    return s if ok else None
def blow(b):
    if len(b) != HT.size: return None
    h = HT.unpack(b); return h if fine(h[1:4] + h[12:13], 4e8) and fine(h[4:7], 1.01) and fine(h[7:10], 2e4) and fine(h[10:14:3], 400) and fine(h[11:12], 400) else None
def clean(b): return "".join(c for c in b[:60].decode("utf8", "ignore") if c.isalnum() or c in " -_.")[:20].strip() or "Spiller"
class Peer:
    def __init__(s, addr, id, key, name): s.addr, s.id, s.key, s.name, s.heard, s.seq, s.state, s.ack, s.sent, s.sentat, s.mine, s.first, s.budget, s.thing, s.placed = addr, id, key, name, time.monotonic(), 0, None, 0, 0, 0., set(), 0, 200., 0, False; s.blows, s.blowat = 400., s.heard; s.land, s.told, s.dug, s.dugat = {}, {}, 40., s.heard
class World:
    def __init__(w, port, data, players, code, bind="0.0.0.0", rebuild=0, per_ip=4, room=.5):
        w.rebuild, w.per_ip, w.again, w.joins, w.new, w.blows, w.bans = rebuild, per_ip, False, {}, {}, {}, set()
        w.code, w.players, w.dir = code.encode(), min(players, GHOST0 - 1), Path(data); w.dir.mkdir(parents=True, exist_ok=True); w.db = d = sqlite3.connect(w.dir / "world.db"); d.execute("pragma journal_mode=wal"); d.execute("pragma synchronous=normal"); d.execute("pragma cache_size=-32000")
        d.executescript("create table if not exists meta(k text primary key, v); create table if not exists hits(n integer primary key, who text, t real, b blob); create table if not exists players(key text primary key, name text, seen real, b blob); create table if not exists crafts(id integer primary key, b blob); create table if not exists cells(cx integer, cy integer, x integer, y integer, z integer, n integer, what integer, who text, t real, primary key(cx,cy,x,y,z)) without rowid; create unique index if not exists cells_n on cells(cx,cy,n);")
        if rebuild and d.execute("delete from hits where t<?", (time.time() - rebuild * 86400,)).rowcount: d.execute("delete from meta where k='world'")   # repaired houses: everybody starts again from the new list
        d.execute("delete from players where seen<?", (time.time() - 90 * 86400,))
        r = d.execute("select v from meta where k='world'").fetchone(); w.id = r[0] if r else secrets.randbits(31) | 1; d.execute("insert or replace into meta values('world',?)", (w.id,)); d.commit()
        w.hits = [(who, b, 0) for who, b in d.execute("select who,b from hits order by n")]; w.crafts = dict(d.execute("select id,b from crafts")); w.saved = {k: [n, t, b] for k, n, t, b in ((k, n, t, grown(b)) for k, n, t, b in d.execute("select key,name,seen,b from players")) if state(b)}
        w.tops, w.digs, w.room, w.full, w.unsaved = {}, {}, room * 2 ** 30, False, False   # the number of the last change in a square of 64 m, as far as asked for: the cells themselves stay on the disk; blows with the spade today by address
        w.fresh, w.dirty, w.moved, w.peers, w.ghosts, w.wrong, w.secret = len(w.hits), set(), set(), {}, {}, {}, secrets.token_bytes(16); w.so = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); w.so.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20); w.so.bind((bind, port)); w.so.settimeout(.02); w.stop = False; w.n = w.serial = 0; w.day = None; w.banned(); w.haunt()
        w.log(f"world {w.id}: {len(w.hits)} blows, {len(w.saved)} players, {len(w.crafts)} moved craft, {w.size() / 2 ** 20:.1f} MB on disk; version {PROTO}, port {w.so.getsockname()[1]}, room for {w.players}, {'with' if code else 'WITHOUT'} access code")
    def banned(w):
        """ban.txt in the data folder: an address or the first 8+ characters of a player's mark from the log, one a line."""
        f = w.dir / "ban.txt"
        try: w.bans = {x for x in (l.split("#")[0].strip().lower() for l in f.read_text(encoding="utf8").splitlines()) if len(x) >= 7} if f.exists() else set()
        except (OSError, ValueError): w.log("ban.txt cannot be read, the old list stays")
    def out(w, ip, key): return ip in w.bans or any(len(x) >= 8 and key.startswith(x) for x in w.bans)
    def often(w, d, ip, sec, most):
        """Whether this address has done something `most` times in the last `sec` seconds; counts this time too when not."""
        now = time.monotonic(); L = [x for x in d.get(ip, []) if x > now - sec]
        if len(d) > 5000: d.clear()
        d[ip] = L if len(L) >= most else L + [now]; return len(L) >= most
    def log(w, s): print(time.strftime("%Y-%m-%d %H:%M:%S"), s, flush=True)
    def send(w, a, t, id=0, n=0, d=b""):
        try: w.so.sendto(HEAD.pack(MAGIC, t, id, n & 0xFFFFFFFF) + d, a)
        except OSError: pass
    def haunt(w):
        """Cars of those who are away stay where they left them: the most recent ones are shown."""
        on = {p.key for p in w.peers.values()}; keep = [k for k, _ in sorted(((k, v[1]) for k, v in w.saved.items() if k not in on and v[1] > time.time() - 30 * 86400), key=lambda q: -q[1])[:GHOSTS]]
        for i, k in list(w.ghosts.items()):
            if k not in keep: del w.ghosts[i]; [w.send(p.addr, BYE, i) for p in w.peers.values()]
        have = set(w.ghosts.values()); free = (i for i in range(GHOST0, GHOST0 + GHOSTS) if i not in w.ghosts)
        for k in keep:
            if k not in have: w.ghosts[next(free)] = k
    def parked(w, k):
        s = list(ST.unpack(w.saved[k][2])); s[0], s[1], s[3] = 1, AWAY, -1; s[10:14] = [0.] * 4; s[14:30] = [0.] * 16; return ST.pack(*s)
    def leave(w, p, why):
        w.peers.pop(p.addr, None); [w.send(q.addr, BYE, p.id) for q in w.peers.values()]; w.haunt(); w.log(f"player {p.id} {why}, {len(w.peers)} left"); w.save()
    def take(w, d, a):
        if len(d) < HEAD.size: return
        m, t, id, n = HEAD.unpack_from(d); b = d[HEAD.size:]; now = time.monotonic(); p = w.peers.get(a)
        if m != MAGIC: return
        if t == JOIN:
            k = int.from_bytes(hmac.new(w.secret, repr(a).encode(), "sha256").digest()[:4], "little") | 1
            if n != k: return w.send(a, TOKEN, 0, k)   # has to show that it hears us, so answers cannot be aimed at others
            if len(b) < 2 or int.from_bytes(b[:2], "little") != PROTO: return w.send(a, OLD, 0, PROTO)
            b = b[2:]
            if p: return w.welcome(p)
            bad = [x for x in w.wrong.get(a[0], []) if x > now - 60]
            if len(bad) >= 8 or len(b) < 36: return w.send(a, DENY)
            if w.code and not hmac.compare_digest(b[:20], hmac.new(w.code, struct.pack("<I", k), "sha1").digest()):
                if len(w.wrong) > 5000: w.wrong.clear()
                w.wrong[a[0]] = bad + [now]; w.log("wrong access code"); return w.send(a, DENY)
            key = hashlib.sha256(b[20:36]).hexdigest(); old = next((q for q in w.peers.values() if q.key == key), None)
            if w.out(a[0], key): return w.send(a, DENY)
            if sum(q.addr[0] == a[0] and q is not old for q in w.peers.values()) >= w.per_ip or w.often(w.joins, a[0], 60, w.per_ip * 5): return w.send(a, FULL)
            if key not in w.saved and w.often(w.new, a[0], 3600, w.per_ip * 5): return w.send(a, FULL)
            if old: w.leave(old, "replaced by a new connection")
            if len(w.peers) >= w.players: return w.send(a, FULL)
            used = {q.id for q in w.peers.values()}; p = Peer(a, next(i for i in range(1, GHOST0) if i not in used), key, w.called(clean(b[36:]))); w.serial += 1; p.first = w.serial; w.peers[a] = p; w.haunt(); w.log(f"player {p.id} joined, mark {key[:12]}, name {p.name}, {len(w.peers)} on"); return w.welcome(p)
        if not p: return
        p.heard = now
        if p.budget < 1: return   # too much at once: ignored, but no debt, or the player would be silent long enough to be lost
        p.budget -= 1
        if t == BYE: w.leave(p, "left")
        elif t == STATE and n > p.seq:
            s = state(b)
            if not s: return
            p.seq, p.state = n, b; [w.send(q.addr, STATE, p.id, n, b) for q in w.peers.values() if q is not p]; w.saved[p.key] = [p.name, time.time(), b]; w.dirty.add(p.key)
            if s[0] == 2 and 0 <= s[3] < 4096 and math.hypot(*s[27:30]) < 100: w.crafts[s[3]] = CR.pack(s[3], *s[21:27]); w.moved.add(s[3])
        elif t == HIT:
            h = blow(b)
            if h and h[0] not in p.mine and len(w.hits) < 60000 and w.allowed(p, h): p.mine.add(h[0]); w.hits.append((p.key, b, p.first))
        elif t == ACK and n <= len(w.hits): p.ack = max(p.ack, n)
        elif t == DIG and 0 < len(b) <= 16 * CE.size and len(b) % CE.size == 0:
            for c in CE.iter_unpack(b): w.dig(p, *c[:4])
        elif t == HAVE and len(b) <= 40 * LA.size and len(b) % LA.size == 0:
            for x, y, k in LA.iter_unpack(b):
                if k <= w.top((x, y)): p.land[x, y] = max(k, p.land.get((x, y), 0))
    def at(w, p):
        """Where the player is: east, north, height in metres. The game sends centimetres from a fixed point, y to the south."""
        s = ST.unpack(p.state); i = (14, 4, 21)[s[0]]; return 676000 + s[i] / 100, 6126000 - s[i + 1] / 100, s[i + 2] / 100
    def size(w): return w.db.execute("select page_count*page_size from pragma_page_count(), pragma_page_size()").fetchone()[0]
    def top(w, c):
        n = w.tops.get(c)
        if n is None:
            if len(w.tops) > 100000: w.tops.clear()
            n = w.tops[c] = w.db.execute("select max(n) from cells where cx=? and cy=?", c).fetchone()[0] or 0
        return n
    def dig(w, p, x, y, z, what):
        """A cell has to be within reach of the player, who gets 40 at once and then 8 a second; an address gets 40000 a day."""
        now = time.monotonic(); p.dug = min(40., p.dug + 8 * (now - p.dugat)); p.dugat = now; ip = p.addr[0]; c = x // CHUNK, y // CHUNK
        if not p.state or not (what < KINDS or what == NATURE) or p.dug < 1 or w.digs.get(ip, 0) >= 40000: return
        if math.dist((x + .5, y + .5, z + .5), w.at(p)) > 14: return
        o = w.db.execute("select what from cells where cx=? and cy=? and x=? and y=? and z=?", (*c, x, y, z)).fetchone()
        if (o[0] if o else NATURE) == what or (w.full and not o): return
        p.dug -= 1; w.digs[ip] = w.digs.get(ip, 0) + 1; w.tops[c] = n = w.top(c) + 1; w.db.execute("insert or replace into cells values(?,?,?,?,?,?,?,?,?)", (*c, x, y, z, n, what, p.key, time.time())); w.unsaved = True
    def show(w, p, now):
        """The holes and buildings around the player, nearest first, until the game says it has them."""
        x, y, _ = w.at(p); x, y = int(x // CHUNK), int(y // CHUNK); left = 3
        for c in sorted(((i, j) for i in range(x - 4, x + 5) for j in range(y - 4, y + 5) if w.top((i, j))), key=lambda c: (c[0] - x) ** 2 + (c[1] - y) ** 2):
            top = w.top(c); have = p.land.get(c, 0); upto, when = p.told.get(c, (0, 0.))
            if have >= top or (upto > have and now < when + .5): continue
            L = w.db.execute("select x,y,z,what,n from cells where cx=? and cy=? and n>? order by n limit 80", (*c, have)).fetchall(); upto = L[-1][4] if len(L) == 80 else top; w.send(p.addr, LAND, 0, have, LA.pack(*c, upto) + b"".join(CE.pack(*q[:4], 0) for q in L)); p.told[c] = upto, now; left -= 1
            if not left: return
    def called(w, n):
        """No two with the same name at a time."""
        used = {q.name.casefold() for q in w.peers.values()}; return next(x for x in [n] + [f"{n[:17]} {i}" for i in range(2, 99)] if x.casefold() not in used)
    def allowed(w, p, h):
        """A blow has to be near the player, who gets 400 at once and then 3 a second; an address gets 5000 a day."""
        now = time.monotonic(); p.blows = min(400., p.blows + 3 * (now - p.blowat)); p.blowat = now; ip = p.addr[0]
        if not p.state or p.blows < 1 or w.blows.get(ip, 0) >= 5000: return False
        s = ST.unpack(p.state)
        if min(math.dist(h[1:4], s[i:i + 3]) for i in (4, 14, 21)) > 1e4: return False
        p.blows -= 1; w.blows[ip] = w.blows.get(ip, 0) + 1; return True
    def welcome(w, p):
        w.send(p.addr, WELCOME, p.id, 0, struct.pack("<III", w.id, len(w.hits), p.key in w.saved))
        if p.key in w.saved: w.send(p.addr, SAVED, p.id, 0, w.saved[p.key][2])
    def tick(w):
        now = time.monotonic(); w.n += 1; dt = .05
        for p in list(w.peers.values()):
            if now > p.heard + 10: w.leave(p, "lost"); continue
            p.budget = min(300., p.budget + 150 * dt)
            if p.sent > p.ack and now > p.sentat + .6: p.sent = p.ack   # not confirmed: once more from there
            for i in range(max(p.sent, p.ack), min(len(w.hits), p.ack + 200, p.sent + 12 if p.sent > p.ack else p.ack + 12)): _, b, own = w.hits[i]; w.send(p.addr, HIT, p.id if own == p.first else 63, i + 1, b); p.sent = i + 1; p.sentat = now
            if w.n % 2 == 0 and p.state: w.show(p, now)
            if w.n % 5 == 0 and w.crafts: L = sorted(w.crafts); p.thing += 1; w.send(p.addr, THING, 0, 0, w.crafts[L[p.thing % len(L)]])
        if w.unsaved and w.n % 40 == 0: w.db.commit(); w.unsaved = False   # holes and buildings are on the disk within two seconds
        if w.n % 40 == 0:   # the name of a player also goes to that player: a sign of life for somebody who is alone
            for i, k in w.ghosts.items(): b, nm = w.parked(k), w.saved[k][0].encode(); [(w.send(q.addr, STATE, i, w.n, b), w.send(q.addr, NAME, i, 0, nm)) for q in w.peers.values()]
            for p in w.peers.values(): [w.send(q.addr, NAME, p.id, 0, p.name.encode()) for q in w.peers.values()]
        if w.n % 200 == 0:
            w.save(); w.banned()
            for p in list(w.peers.values()):
                if w.out(p.addr[0], p.key): w.send(p.addr, DENY); w.leave(p, "banned")
        if w.rebuild and w.n > 72000 and w.n % 1200 == 0 and time.strftime("%H") == "05" and w.db.execute("select 1 from hits where t<? limit 1", (time.time() - w.rebuild * 86400,)).fetchone(): w.again = w.stop = True   # mend the old damage while most are asleep
    def save(w):
        d = w.db; t = time.time(); d.executemany("insert into hits(who,t,b) values(?,?,?)", [(k, t, b) for k, b, _ in w.hits[w.fresh:]]); w.fresh = len(w.hits); d.executemany("insert or replace into players values(?,?,?,?)", [(k, *w.saved[k]) for k in w.dirty]); d.executemany("insert or replace into crafts values(?,?)", [(i, w.crafts[i]) for i in w.moved]); w.unsaved = False; w.full = w.size() > w.room; d.commit(); w.dirty.clear(); w.moved.clear(); day = time.strftime("%Y-%m-%d")
        if day != w.day:   # one copy a day, a week back
            w.day = day; w.blows.clear(); w.digs.clear(); threading.Thread(target=w.copy, args=(w.dir / f"backup-{day}.db",)).start()
    def copy(w, f):
        """A copy of the whole world as it is at this moment, made beside the running game."""
        q = f.with_suffix(".part"); q.unlink(missing_ok=True); c = sqlite3.connect(w.dir / "world.db"); c.execute("vacuum into ?", (str(q),)); c.close(); q.replace(f); [q.unlink() for q in sorted(w.dir.glob("backup-*.db"))[:-7]]
    def run(w):
        nxt = time.monotonic()
        while not w.stop:
            try: d, a = w.so.recvfrom(2048); w.take(d, a)
            except (TimeoutError, socket.timeout, ConnectionResetError): pass
            except Exception as e: w.log(f"ignored a packet: {type(e).__name__}")
            if time.monotonic() >= nxt: nxt = max(nxt + .05, time.monotonic() - .2); w.tick()
        [w.send(p.addr, BYE, 0) for p in w.peers.values()]; w.save(); w.db.close(); w.log("saved and closed")
if __name__ == "__main__":
    q = argparse.ArgumentParser(); q.add_argument("--port", type=int, default=7787); q.add_argument("--data", default="world"); q.add_argument("--players", type=int, default=16); q.add_argument("--bind", default="0.0.0.0"); q.add_argument("--rebuild", type=float, default=0, help="mend houses after this many days, at start and at 5 in the morning (0: never)"); q.add_argument("--per-ip", type=int, default=4, help="players at a time from one address"); q.add_argument("--forget", metavar="MARK", help="undo all damage, holes and buildings by this player and stop; the server must not be running"); q.add_argument("--room", type=float, default=.5, help="GB the world may take on the disk before nothing new can be dug or built (its daily copies come on top)"); q.add_argument("--open", action="store_true", help="allow running without an access code"); o = q.parse_args()
    if o.forget:
        if len(o.forget) < 8 or not all(c in "0123456789abcdef" for c in o.forget): sys.exit("At least 8 characters of the mark from the log.")
        d = sqlite3.connect(Path(o.data) / "world.db"); n = d.execute("delete from hits where who like ?", (o.forget + "%",)).rowcount
        L = d.execute("select cx,cy,x,y,z from cells where who like ? and what<>255", (o.forget + "%",)).fetchall() if d.execute("select 1 from sqlite_master where name='cells'").fetchone() else []; c = len(L)
        for k in L: d.execute("update cells set what=255, n=(select max(n)+1 from cells where cx=? and cy=?) where cx=? and cy=? and x=? and y=? and z=?", (*k[:2], *k))   # as a change of its own, so that those who saw it are told
        if n: d.execute("delete from meta where k='world'")
        d.commit(); d.close(); sys.exit(f"{n} blows undone, {c} cells as they were")
    f = os.environ.get("DENMARK_CODE_FILE"); code = (Path(f).read_text(encoding="utf8") if f else os.environ.get("DENMARK_CODE", "")).strip()
    if not code and not o.open: sys.exit("Set DENMARK_CODE, or use --open on a closed network.")
    W = None
    for g in (signal.SIGTERM, signal.SIGINT): signal.signal(g, lambda *_: (setattr(W, "again", False), setattr(W, "stop", True)) if W else sys.exit(0))
    while W is None or W.again: W = World(o.port, o.data, o.players, code, o.bind, o.rebuild, o.per_ip, o.room); W.run(); W.so.close()
