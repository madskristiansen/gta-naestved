"""Plays several players against a real server process, restarts it in between, and checks what the world remembers. python test_server.py"""
import hashlib, hmac, os, random, signal, socket, struct, subprocess, sys, tempfile, time
from pathlib import Path
import denmark_server as D, check_sync, sqlite3
PORT = 17787; CODE = "prøve-kode"; A = ("127.0.0.1", PORT); tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True); ok = True
def check(n, v): global ok; ok &= bool(v); print("ok  " if v else "FAIL", n); print(f"::error::{n}") if not v and os.environ.get("GITHUB_ACTIONS") else None
def start(*more, code=CODE):
    p = subprocess.Popen([sys.executable, str(Path(__file__).with_name("denmark_server.py")), "--port", str(PORT), "--data", tmp.name, "--bind", "127.0.0.1", *(more or ("--per-ip", "99"))], env={**os.environ, "DENMARK_CODE": code, "PYTHONUTF8": "1"}, creationflags=getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)); time.sleep(.8); return p
def end(p, hard=False): p.kill() if hard else p.send_signal(signal.CTRL_BREAK_EVENT if os.name == "nt" else signal.SIGTERM); p.wait(10)
class P:
    def __init__(s, name, key, code=CODE, loss=0., proto=D.PROTO): s.proto, s.old = proto, None; s.so = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.so.bind(("127.0.0.1", 0)); s.so.setblocking(False); s.name, s.key, s.code, s.loss, s.token, s.id, s.seq, s.k, s.world, s.saved, s.denied, s.hits, s.got, s.names, s.byes, s.things, s.full = name, key, code, loss, 0, None, 0, 0, None, None, False, {}, {}, {}, [], {}, False; s.land = {}; s.upto = {}
    def tx(s, t, n=0, d=b""): s.so.sendto(D.HEAD.pack(D.MAGIC, t, s.id or 0, n) + d, A)
    def rx(s):
        while True:
            try: d, _ = s.so.recvfrom(2048)
            except (BlockingIOError, ConnectionResetError): return
            if random.random() < s.loss: continue
            m, t, i, n = D.HEAD.unpack_from(d); b = d[D.HEAD.size:]
            if t == D.TOKEN: s.token = n; s.join()
            elif t == D.WELCOME: s.id = i; s.world, s.total, s.has = struct.unpack("<III", b)
            elif t == D.SAVED: s.saved = D.ST.unpack(b)
            elif t == D.DENY: s.denied = True
            elif t == D.FULL: s.full = True
            elif t == D.OLD: s.old = n
            elif t == D.HIT: s.hits[n] = (i, b)
            elif t == D.STATE: s.got[i] = D.ST.unpack(b)
            elif t == D.NAME: s.names[i] = b.decode()
            elif t == D.BYE: s.byes.append(i); s.got.pop(i, None)
            elif t == D.LAND:
                x, y, up = D.LA.unpack_from(b); L = s.land.setdefault((x, y), []); k = s.upto.get((x, y), 0)
                if n == k: L += D.CE.iter_unpack(b[12:]); k = s.upto[x, y] = up
                s.tx(D.HAVE, 0, D.LA.pack(x, y, k))
            elif t == D.THING: q = D.CR.unpack(b); s.things[q[0]] = q
    def join(s): s.tx(D.JOIN, s.token, struct.pack("<H", s.proto) + hmac.new(s.code.encode(), struct.pack("<I", s.token), "sha1").digest() + s.key + s.name.encode())
    def dig(s, *c): s.tx(D.DIG, 0, b"".join(D.CE.pack(*q, 0) for q in c))
    def cells(s): return {q[:3]: q[3] for L in s.land.values() for q in L}
    def ack(s):
        n = 0
        while n + 1 in s.hits: n += 1
        s.tx(D.ACK, n); return n
    def state(s, kind=0, car=(100., 200., 300.), model=2, craft=-1, cp=(0., 0., 0.), cv=0., plate=b"QX47123"): s.seq += 1; s.tx(D.STATE, s.seq, D.ST.pack(kind, 0, 0, craft, *car, 0, 90, 0, 0, 0, 0, 0, 1., 2., 3., 0, 0, 0, 45, *cp, 0, 10, 0, cv, 0, 0, model, 9, 8, 7, 3, 50, 25, 129, plate))
    def hit(s, x, again=5):
        s.k += 1; b = D.HT.pack(s.k, x, 5, 6, 1, 0, 0, 900, 0, 0, 90, 100, 10, 230)
        for _ in range(again): s.tx(D.HIT, 0, b)
def run(ps, sec, each=None):
    e = time.time() + sec
    while time.time() < e:
        for p in ps:
            p.rx()
            if p.id is None and not p.denied: p.join() if p.token else p.tx(D.JOIN)
            elif p.id is not None: p.ack(); (each or (lambda q: q.state()))(p)
        time.sleep(.05)
sv = start()
try:
    check("the game and the server have the same packets", not check_sync.problems())
    o1, o2 = P("Gammel", b"1" * 16, proto=D.PROTO - 1), P("Ny", b"2" * 16, proto=D.PROTO + 1); run([o1, o2], 1.2); check("older and newer games are told which version the server has, and stay out", o1.id is o2.id is None and o1.old == o2.old == D.PROTO)
    a, b, x = P("Anna Ærø", b"A" * 16), P("Bo", b"B" * 16, loss=.4), P("Tyv", b"C" * 16, code="forkert"); run([a, b, x], 1.5); check("two join, wrong code refused", a.id and b.id and x.id is None and x.denied); check("they see each other, with car model and name", b.id in a.got and a.got[b.id][30] == 2 and a.got[b.id][34:] == (3, 50, 25, 129) and a.names.get(b.id) == "Bo" or run([a, b], 2.2) or a.names.get(b.id) == "Bo"); check("no saved place the first time", a.saved is None)
    T = time.time()
    for i in range(300): a.hit(float(i), 2); a.rx(); b.rx(); (a.state(), b.state(), a.ack(), b.ack()) if i % 6 == 0 else None; time.sleep(max(0, T + i * .019 - time.time()))   # within the allowed rate
    for i in range(200): x.so.sendto(random.choice([b"", b"x", random.randbytes(300), D.HEAD.pack(D.MAGIC, D.STATE, 1, 5) + b"\xff" * D.ST.size, D.HEAD.pack(D.MAGIC, D.HIT, 1, 5) + b"\0" * D.HT.size]), A); a.tx(D.HIT, 0, b"\xff" * D.HT.size) if i % 20 == 0 else None
    T = time.time()
    while time.time() < T + 25 and not (len(a.hits) == 300 and b.ack() == 300): run([a, b], .3)
    n = b.ack(); print(f"    first player has {len(a.hits)}, the one losing 40% has {n} after {time.time() - T:.1f} s"); check(f"blows are counted once and arrive in order despite 40% loss ({n})", n == len(a.hits) and n == 300); check("own blows are marked as own, others' are not", all(v[0] == a.id for v in a.hits.values()) and all(v[0] == 63 for v in b.hits.values()))
    run([a, b], .6, lambda q: q.state(2, craft=7, cp=(5000., 6000., 70.), car=(111., 222., 333.), model=5) if q is a else q.state()); run([a, b], .5, lambda q: q.state(1, car=(111., 222., 333.), model=5) if q is a else q.state()); world = a.world
    b.loss = 0; a.tx(D.BYE); run([b], 6.5); g = [i for i in b.got if i >= 17]; print("   ", {i: (v[0], v[1], v[4], v[30]) for i, v in b.got.items()}, b.names, b.byes); check("the car of one who left stays, parked", len(g) == 1 and b.got[g[0]][30] == 5 and b.got[g[0]][1] == 8 and b.got[g[0]][4] == 111 and b.names.get(g[0]) == "Anna Ærø"); check("the moved plane stands where it was left", b.things.get(7, (0,) * 7)[1:4] == (5000., 6000., 70.))
    end(sv); q = sqlite3.connect(Path(tmp.name) / "world.db"); q.execute("update players set b=substr(b,1,113)"); q.commit(); q.close()   # as an older server left it
    sv = start(); a2 = P("Anna", b"A" * 16); c = P("Ny", b"D" * 16); run([a2, c], 4); check("after a restart: same world, own place and car back", a2.world == world and a2.saved and a2.saved[4:7] == (111., 222., 333.) and a2.saved[30] == 5); check("after a restart: a new player gets all damage", c.ack() == n and c.saved is None and [c.hits[i][1] for i in range(1, n + 1)] == [b.hits[i][1] for i in range(1, n + 1)]); check("the plane is still there", 7 in c.things)
    c.hit(9999.); run([a2, c], 11); end(sv, True); sv = start(); e = P("Efter", b"E" * 16); run([e], 4); check("after a crash of the server nothing older than 10 s is lost", e.ack() == n + 1)
    # digging and building: the test players stand at 1, 2, 3 cm from the fixed point
    e.loss = .4; g = P("Graver", b"G" * 16); run([e, g], 1.5); X, Y = 676000, 6125999; g.dig((X, Y, -1, 0), (X + 1, Y, -1, 0), (X, Y, 0, 3)); g.dig((X + 500, Y, 0, 3), (X, Y, 900, 3), (X, Y, 1, 77)); g.tx(D.DIG, 0, b"x" * 13); run([e, g], 3)
    check("holes and buildings are seen by others, also with 40% loss; nothing out of reach or unknown", e.cells() == g.cells() == {(X, Y, -1): 0, (X + 1, Y, -1): 0, (X, Y, 0): 3})
    for i in range(200): g.dig((X - 1 - i % 5, Y - 1 - i // 5 % 5, i // 25, 1))
    run([e, g], 4); T = time.time()
    while time.time() < T + 16 and e.cells() != g.cells(): run([e, g], .3)   # with 40% loss it may take a slow machine longer
    k = len(g.cells()); check(f"nobody digs without end ({k - 3} of 200 at once)", 35 < k - 3 < 80 and e.cells() == g.cells()); g.dig((X, Y, 0, 255)); run([e, g], 3); check("a cell can be put back", e.cells()[X, Y, 0] == 255)
    end(sv, True); sv = start(); e, h = P("Efter", b"E" * 16), P("Senere", b"H" * 16); run([e, h], 4); check("they are there after a crash 3 s later, also for somebody new", h.cells() == g.cells()); h.tx(D.BYE); run([e], .3); n = e.ack() - 1
    many = [P(f"S{i}", bytes([i + 100]) * 16) for i in range(18)]; run([e] + many, 3); check("at most 16 at a time", sum(p.id is not None for p in many) == 15 and any(p.full for p in many)); k = len(e.hits); [e.hit(1., 1) for _ in range(2000)]; run([e], 5); check(f"a flood is cut off ({len(e.hits) - k} of 2000 let through)", len(e.hits) - k < 600); check("a daily copy is kept", len(list(Path(tmp.name).glob("backup-*.db"))) >= 1)
    # open to everybody: ordinary limits, no access code
    end(sv); tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True); sv = start("--open", code="")
    u, v = P("Ib", b"U" * 16, code="ligemeget"), P("ib", b"V" * 16, code=""); run([u, v], 3); check("open: anybody gets in, two with one name are told apart", u.id and v.id and v.names.get(u.id) != v.names.get(v.id))
    for i in range(20): u.hit(50000. + i, 2); v.hit(float(i), 2)
    run([u, v], 1.5); check(f"blows far from the player do not count ({len(v.hits)})", len(v.hits) == 20)
    T = time.time()
    while time.time() < T + 8: v.hit(1., 1); v.hit(1., 1); u.rx(); v.rx(); u.ack(); v.ack(); (u.state(), v.state()) if v.k % 10 == 0 else None; time.sleep(.012)
    run([u, v], 1.5); check(f"somebody who smashes all the time is slowed down ({len(v.hits)} of {v.k})", 350 < len(v.hits) < 440 < v.k)
    more = [P(f"M{i}", bytes([i + 50]) * 16) for i in range(4)]; run([u, v] + more, 2); check("at most 4 from one address", sum(p.id is not None for p in more) == 2 and any(p.full for p in more))
    run([u, v] + more, 9); more[0].tx(D.BYE); run([u, v] + [p for p in more[1:] if p.id], .5); w2 = P("Efter", b"\xee" * 16); run([u, v, w2] + [p for p in more[1:] if p.id], 1.5); check("one who keeps knocking does not lock the others at that address out", w2.id is not None)
    mark = hashlib.sha256(b"V" * 16).hexdigest()[:12]; Path(tmp.name, "ban.txt").write_text(mark + "  # smashes everything\n", encoding="utf8"); T = time.time()
    while time.time() < T + 20 and not (v.denied and v.id in u.byes): run([u, v], .25)
    T = time.time() - T; check(f"a banned player is put out, the others stay (after {T:.1f} s; told {v.denied}, seen by the others {v.id in u.byes}, others put out {u.denied})", v.denied and v.id in u.byes and not u.denied and T < 12)
    z = P("Ny", b"V" * 16); run([u, z], 1.5); check("and does not get in again", z.id is None and z.denied)
    n0 = len(u.hits); end(sv); q = subprocess.run([sys.executable, str(Path(__file__).with_name("denmark_server.py")), "--data", tmp.name, "--forget", mark], capture_output=True, text=True); print("   ", q.stderr.strip()); sv = start("--open", code=""); y = P("Bagefter", b"Y" * 16); run([y], 2); check(f"the damage of one player can be undone ({n0} -> {y.total})", n0 > 300 and y.total == 0 and y.world != u.world)
finally: end(sv)
print("ALL OK" if ok else "FAILED"); sys.exit(not ok)
