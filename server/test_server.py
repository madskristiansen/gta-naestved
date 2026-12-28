"""Plays several players against a real server process, restarts it in between, and checks what the world remembers. python test_server.py"""
import hashlib, hmac, os, random, signal, socket, struct, subprocess, sys, tempfile, time
from pathlib import Path
import denmark_server as D
PORT = 17787; CODE = "prøve-kode"; A = ("127.0.0.1", PORT); tmp = tempfile.TemporaryDirectory(ignore_cleanup_errors=True); ok = True
def check(n, v): global ok; ok &= bool(v); print("ok  " if v else "FAIL", n)
def start():
    p = subprocess.Popen([sys.executable, str(Path(__file__).with_name("denmark_server.py")), "--port", str(PORT), "--data", tmp.name, "--bind", "127.0.0.1"], env={**os.environ, "DENMARK_CODE": CODE, "PYTHONUTF8": "1"}, creationflags=getattr(subprocess, "CREATE_NEW_PROCESS_GROUP", 0)); time.sleep(.8); return p
def end(p, hard=False): p.kill() if hard else p.send_signal(signal.CTRL_BREAK_EVENT if os.name == "nt" else signal.SIGTERM); p.wait(10)
class P:
    def __init__(s, name, key, code=CODE, loss=0.): s.so = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.so.bind(("127.0.0.1", 0)); s.so.setblocking(False); s.name, s.key, s.code, s.loss, s.token, s.id, s.seq, s.k, s.world, s.saved, s.denied, s.hits, s.got, s.names, s.byes, s.things, s.full = name, key, code, loss, 0, None, 0, 0, None, None, False, {}, {}, {}, [], {}, False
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
            elif t == D.HIT: s.hits[n] = (i, b)
            elif t == D.STATE: s.got[i] = D.ST.unpack(b)
            elif t == D.NAME: s.names[i] = b.decode()
            elif t == D.BYE: s.byes.append(i); s.got.pop(i, None)
            elif t == D.THING: q = D.CR.unpack(b); s.things[q[0]] = q
    def join(s): s.tx(D.JOIN, s.token, hmac.new(s.code.encode(), struct.pack("<I", s.token), "sha1").digest() + s.key + s.name.encode())
    def ack(s):
        n = 0
        while n + 1 in s.hits: n += 1
        s.tx(D.ACK, n); return n
    def state(s, kind=0, car=(100., 200., 300.), model=2, craft=-1, cp=(0., 0., 0.), cv=0.): s.seq += 1; s.tx(D.STATE, s.seq, D.ST.pack(kind, 0, 0, craft, *car, 0, 90, 0, 0, 0, 0, 0, 1., 2., 3., 0, 0, 0, 45, *cp, 0, 10, 0, cv, 0, 0, model, 9, 8, 7))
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
    a, b, x = P("Anna Ærø", b"A" * 16), P("Bo", b"B" * 16, loss=.4), P("Tyv", b"C" * 16, code="forkert"); run([a, b, x], 1.5); check("two join, wrong code refused", a.id and b.id and x.id is None and x.denied); check("they see each other, with car model and name", b.id in a.got and a.got[b.id][30] == 2 and a.names.get(b.id) == "Bo" or run([a, b], 2.2) or a.names.get(b.id) == "Bo"); check("no saved place the first time", a.saved is None)
    T = time.time()
    for i in range(300): a.hit(float(i), 2); a.rx(); b.rx(); (a.state(), b.state(), a.ack(), b.ack()) if i % 6 == 0 else None; time.sleep(max(0, T + i * .019 - time.time()))   # within the allowed rate
    for i in range(200): x.so.sendto(random.choice([b"", b"x", random.randbytes(300), D.HEAD.pack(D.MAGIC, D.STATE, 1, 5) + b"\xff" * D.ST.size, D.HEAD.pack(D.MAGIC, D.HIT, 1, 5) + b"\0" * D.HT.size]), A); a.tx(D.HIT, 0, b"\xff" * D.HT.size) if i % 20 == 0 else None
    T = time.time()
    while time.time() < T + 25 and not (len(a.hits) == 300 and b.ack() == 300): run([a, b], .3)
    n = b.ack(); print(f"    first player has {len(a.hits)}, the one losing 40% has {n} after {time.time() - T:.1f} s"); check(f"blows are counted once and arrive in order despite 40% loss ({n})", n == len(a.hits) and n == 300); check("own blows are marked as own, others' are not", all(v[0] == a.id for v in a.hits.values()) and all(v[0] == 63 for v in b.hits.values()))
    run([a, b], .6, lambda q: q.state(2, craft=7, cp=(5000., 6000., 70.), car=(111., 222., 333.), model=5) if q is a else q.state()); run([a, b], .5, lambda q: q.state(1, car=(111., 222., 333.), model=5) if q is a else q.state()); world = a.world
    a.tx(D.BYE); run([b], 6.5); g = [i for i in b.got if i >= 17]; print("   ", {i: (v[0], v[1], v[4], v[30]) for i, v in b.got.items()}, b.names, b.byes); check("the car of one who left stays, parked", len(g) == 1 and b.got[g[0]][30] == 5 and b.got[g[0]][1] == 8 and b.got[g[0]][4] == 111 and b.names.get(g[0]) == "Anna Ærø"); check("the moved plane stands where it was left", b.things.get(7, (0,) * 7)[1:4] == (5000., 6000., 70.))
    end(sv); sv = start(); a2 = P("Anna", b"A" * 16); c = P("Ny", b"D" * 16); run([a2, c], 4); check("after a restart: same world, own place and car back", a2.world == world and a2.saved and a2.saved[4:7] == (111., 222., 333.) and a2.saved[30] == 5); check("after a restart: a new player gets all damage", c.ack() == n and c.saved is None and [c.hits[i][1] for i in range(1, n + 1)] == [b.hits[i][1] for i in range(1, n + 1)]); check("the plane is still there", 7 in c.things)
    c.hit(9999.); run([a2, c], 11); end(sv, True); sv = start(); e = P("Efter", b"E" * 16); run([e], 4); check("after a crash of the server nothing older than 10 s is lost", e.ack() == n + 1)
    many = [P(f"S{i}", bytes([i + 100]) * 16) for i in range(18)]; run([e] + many, 3); check("at most 16 at a time", sum(p.id is not None for p in many) == 15 and any(p.full for p in many)); k = len(e.hits); [e.hit(1., 1) for _ in range(2000)]; run([e], 5); check(f"a flood is cut off ({len(e.hits) - k} of 2000 let through)", len(e.hits) - k < 600); check("a daily copy is kept", len(list(Path(tmp.name).glob("backup-*.db"))) >= 1)
finally: end(sv)
print("ALL OK" if ok else "FAILED"); sys.exit(not ok)
