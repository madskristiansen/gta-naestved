"""The shared, persistent world: passes players' movements on to each other and remembers broken houses, players, their cars and moved planes and boats.
python denmark_server.py [--port 7787] [--data ./world] [--players 16]     Access code: environment variable DENMARK_CODE (or DENMARK_CODE_FILE). Python 3.9+, no packages.
Everything from outside is checked for size, numbers and rate before use. Protocol: game/Denmark/Source/Denmark/DkNet.cpp"""
import argparse, hashlib, hmac, math, os, secrets, signal, socket, sqlite3, struct, sys, time
from pathlib import Path
MAGIC = 0x324E4B44; JOIN, TOKEN, WELCOME, STATE, HIT, AIR, BYE, NAME, FULL, SAVED, THING, ACK, DENY = range(1, 14)
HEAD = struct.Struct("<IBBI"); ST = struct.Struct("<BBBh3f3f3ff3f3ff3f3f3f4B"); HT = struct.Struct("<I9f4f"); CR = struct.Struct("<h6f"); GHOST0, GHOSTS, AWAY = 17, 24, 8
fine = lambda v, lim: all(math.isfinite(x) and abs(x) <= lim for x in v)
def state(b):
    """The unpacked state when it is believable, else None. 0-3 kind flags crafttype craft, 4 car, 7 turn, 10 speed, 13 steer, 14 person, 17 speed, 20 yaw, 21 craft, 24 turn, 27 speed, 30 model, 31 colour"""
    if len(b) != ST.size: return None
    s = ST.unpack(b); ok = s[0] < 3 and s[2] < 4 and s[30] < 32 and fine(s[4:7] + s[14:17] + s[21:24], 4e6) and fine(s[7:10] + s[24:27] + s[20:21], 720) and fine(s[10:13] + s[17:20] + s[27:30][:0] + s[27:30], 3e4) and fine(s[13:14], 90)
    return s if ok else None
def blow(b):
    if len(b) != HT.size: return None
    h = HT.unpack(b); return h if fine(h[1:4] + h[12:13], 4e6) and fine(h[4:7], 1.01) and fine(h[7:10], 2e4) and fine(h[10:14:3], 400) and fine(h[11:12], 400) else None
def clean(b): return "".join(c for c in b[:60].decode("utf8", "ignore") if c.isalnum() or c in " -_.")[:20].strip() or "Spiller"
class Peer:
    def __init__(s, addr, id, key, name): s.addr, s.id, s.key, s.name, s.heard, s.seq, s.state, s.ack, s.sent, s.sentat, s.mine, s.first, s.budget, s.thing, s.placed = addr, id, key, name, time.monotonic(), 0, None, 0, 0, 0., set(), 0, 200., 0, False
class World:
    def __init__(w, port, data, players, code, bind="0.0.0.0", rebuild=0):
        w.code, w.players, w.dir = code.encode(), min(players, GHOST0 - 1), Path(data); w.dir.mkdir(parents=True, exist_ok=True); w.db = d = sqlite3.connect(w.dir / "world.db"); d.execute("pragma journal_mode=wal")
        d.executescript("create table if not exists meta(k text primary key, v); create table if not exists hits(n integer primary key, who text, t real, b blob); create table if not exists players(key text primary key, name text, seen real, b blob); create table if not exists crafts(id integer primary key, b blob);")
        if rebuild and d.execute("delete from hits where t<?", (time.time() - rebuild * 86400,)).rowcount: d.execute("delete from meta where k='world'")   # repaired houses: everybody starts again from the new list
        r = d.execute("select v from meta where k='world'").fetchone(); w.id = r[0] if r else secrets.randbits(31) | 1; d.execute("insert or replace into meta values('world',?)", (w.id,)); d.commit()
        w.hits = [(who, b, 0) for who, b in d.execute("select who,b from hits order by n")]; w.crafts = dict(d.execute("select id,b from crafts")); w.saved = {k: [n, t, b] for k, n, t, b in d.execute("select key,name,seen,b from players") if state(b)}
        w.fresh, w.dirty, w.moved, w.peers, w.ghosts, w.wrong, w.secret = len(w.hits), set(), set(), {}, {}, {}, secrets.token_bytes(16); w.so = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); w.so.setsockopt(socket.SOL_SOCKET, socket.SO_RCVBUF, 1 << 20); w.so.bind((bind, port)); w.so.settimeout(.02); w.stop = False; w.n = w.serial = 0; w.day = None; w.haunt()
        w.log(f"world {w.id}: {len(w.hits)} blows, {len(w.saved)} players, {len(w.crafts)} moved craft; port {w.so.getsockname()[1]}, room for {w.players}, {'with' if code else 'WITHOUT'} access code")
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
            if p: return w.welcome(p)
            bad = [x for x in w.wrong.get(a[0], []) if x > now - 60]
            if len(bad) >= 8 or len(b) < 36: return w.send(a, DENY)
            if w.code and not hmac.compare_digest(b[:20], hmac.new(w.code, struct.pack("<I", k), "sha1").digest()):
                if len(w.wrong) > 5000: w.wrong.clear()
                w.wrong[a[0]] = bad + [now]; w.log("wrong access code"); return w.send(a, DENY)
            key = hashlib.sha256(b[20:36]).hexdigest(); old = next((q for q in w.peers.values() if q.key == key), None)
            if old: w.leave(old, "replaced by a new connection")
            if len(w.peers) >= w.players: return w.send(a, FULL)
            used = {q.id for q in w.peers.values()}; p = Peer(a, next(i for i in range(1, GHOST0) if i not in used), key, clean(b[36:])); w.serial += 1; p.first = w.serial; w.peers[a] = p; w.haunt(); w.log(f"player {p.id} joined, {len(w.peers)} on"); return w.welcome(p)
        if not p: return
        p.budget -= 1
        if p.budget < 0: return
        p.heard = now
        if t == BYE: w.leave(p, "left")
        elif t == STATE and n > p.seq:
            s = state(b)
            if not s: return
            p.seq, p.state = n, b; [w.send(q.addr, STATE, p.id, n, b) for q in w.peers.values() if q is not p]; w.saved[p.key] = [p.name, time.time(), b]; w.dirty.add(p.key)
            if s[0] == 2 and 0 <= s[3] < 4096 and math.hypot(*s[27:30]) < 100: w.crafts[s[3]] = CR.pack(s[3], *s[21:27]); w.moved.add(s[3])
        elif t == HIT:
            h = blow(b)
            if h and h[0] not in p.mine and len(w.hits) < 200000: p.mine.add(h[0]); w.hits.append((p.key, b, p.first))
        elif t == ACK and n <= len(w.hits): p.ack = max(p.ack, n)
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
            if w.n % 5 == 0 and w.crafts: L = sorted(w.crafts); p.thing += 1; w.send(p.addr, THING, 0, 0, w.crafts[L[p.thing % len(L)]])
        if w.n % 40 == 0:   # the name of a player also goes to that player: a sign of life for somebody who is alone
            for i, k in w.ghosts.items(): b, nm = w.parked(k), w.saved[k][0].encode(); [(w.send(q.addr, STATE, i, w.n, b), w.send(q.addr, NAME, i, 0, nm)) for q in w.peers.values()]
            for p in w.peers.values(): [w.send(q.addr, NAME, p.id, 0, p.name.encode()) for q in w.peers.values()]
        if w.n % 200 == 0: w.save()
    def save(w):
        d = w.db; t = time.time(); d.executemany("insert into hits(who,t,b) values(?,?,?)", [(k, t, b) for k, b, _ in w.hits[w.fresh:]]); w.fresh = len(w.hits); d.executemany("insert or replace into players values(?,?,?,?)", [(k, *w.saved[k]) for k in w.dirty]); d.executemany("insert or replace into crafts values(?,?)", [(i, w.crafts[i]) for i in w.moved]); d.commit(); w.dirty.clear(); w.moved.clear(); day = time.strftime("%Y-%m-%d")
        if day != w.day:   # one copy a day, a week back
            w.day = day; c = sqlite3.connect(w.dir / f"backup-{day}.db"); d.backup(c); c.close(); [q.unlink() for q in sorted(w.dir.glob("backup-*.db"))[:-7]]
    def run(w):
        nxt = time.monotonic()
        while not w.stop:
            try: d, a = w.so.recvfrom(2048); w.take(d, a)
            except (TimeoutError, socket.timeout, ConnectionResetError): pass
            except Exception as e: w.log(f"ignored a packet: {type(e).__name__}")
            if time.monotonic() >= nxt: nxt = max(nxt + .05, time.monotonic() - .2); w.tick()
        [w.send(p.addr, BYE, 0) for p in w.peers.values()]; w.save(); w.db.close(); w.log("saved and closed")
if __name__ == "__main__":
    q = argparse.ArgumentParser(); q.add_argument("--port", type=int, default=7787); q.add_argument("--data", default="world"); q.add_argument("--players", type=int, default=16); q.add_argument("--bind", default="0.0.0.0"); q.add_argument("--rebuild", type=float, default=0, help="repair houses after this many days, at start (0: never)"); q.add_argument("--open", action="store_true", help="allow running without an access code"); o = q.parse_args()
    f = os.environ.get("DENMARK_CODE_FILE"); code = (Path(f).read_text(encoding="utf8") if f else os.environ.get("DENMARK_CODE", "")).strip()
    if not code and not o.open: sys.exit("Set DENMARK_CODE, or use --open on a closed network.")
    W = World(o.port, o.data, o.players, code, o.bind, o.rebuild)
    for g in (signal.SIGTERM, signal.SIGINT): signal.signal(g, lambda *_: setattr(W, "stop", True))
    W.run()
