"""A stand-in player for testing multiplayer without a second PC. Speaks the game's own protocol (DkNet.cpp) on this machine only.
  net_player.py join [seconds]   joins a running host, walks, drives, sends bad packets, reports what it gets back
  net_player.py host [seconds]   is the host that the game joins with -DkJoin=127.0.0.1"""
import socket, struct, sys, time, math, random
M = 0x314E4B44; H = struct.Struct("<IBBI"); S = struct.Struct("<BBBh3f3f3ff3f3ff3f3f3f"); AIR = struct.Struct("<ffi10fi")
HIT = struct.Struct("<I9f4f"); mode = sys.argv[1]; secs = float(sys.argv[2]) if len(sys.argv) > 2 else 40
X0, Y0 = (675406.4 - 676000) * 100, -(6123925.6 - 6126000) * 100; so = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); so.setblocking(False); so.bind(("127.0.0.1", 7787 if mode == "host" else 0))
got = {}; peer = ("127.0.0.1", 7787) if mode == "join" else None; token = 0; me = 0 if mode == "host" else None; seq = 0; first = last = None; t0 = time.time(); base = None; nxt = 0; air = 0; bad = 0; names = set(); weather = None
def send(t, n, d=b"", i=None): so.sendto(H.pack(M, t, i if i is not None else (me or 0), n) + d, peer)
def state(t):
    x, y, z = base or (X0, Y0, 1000.); k = 1 if t % 20 > 10 else 0; r = 700; a = t * .5; px, py = x + r * math.cos(a), y + r * math.sin(a); v = (-r * .5 * math.sin(a), r * .5 * math.cos(a), 0.); yaw = math.degrees(math.atan2(v[1], v[0]))
    return S.pack(k, 0, 0, -1, px, py, z - 80, 0, yaw, 0, *(v if k else (0, 0, 0)), 5, x + 300, y + 60 * math.sin(t), z, 0, 60 * math.cos(t), 0, 90, *[0.] * 9)
while time.time() - t0 < secs:
    t = time.time() - t0
    while True:
        try: d, a = so.recvfrom(2048)
        except (BlockingIOError, ConnectionResetError): break
        if len(d) < H.size: continue
        m, ty, i, n = H.unpack_from(d); b = d[H.size:]; got[ty] = got.get(ty, 0) + 1
        if mode == "host" and ty == 1: peer = a; send(3 if n == 77 else 2, 77, i=1) ; names.add(b.decode())
        if mode == "join" and ty == 2: token = n
        if mode == "join" and ty == 3 and me is None: me = i; print(f"joined as {i} after {t:.1f} s")
        if ty == 4: q = S.unpack(b); last = q; first = first or q; base = base or q[15:18] if any(q[15:18]) else base
        if ty == 6: weather = AIR.unpack(b)
        if ty == 8: names.add(b.decode())
        if ty == 5: print("blow from the game", HIT.unpack(b)[:4]) if got[5] < 3 else None
    if peer and t > nxt:
        nxt = t + .05
        if mode == "join" and me is None: nxt = t + .5; send(1, token, "Test Ærø".encode())
        else:
            seq += 1; send(4, seq, state(t))
            if mode == "host" and t > air: air = t + 1; send(6, 0, AIR.pack(21.5, 1, 2552, 1, 3, 0, 0, 7, 250, 12, 7000, 8, 95, 63)); send(8, 0, b"Testvaert")
            if random.random() < .3:   # broken and hostile packets must do nothing
                bad += 1; so.sendto(random.choice([b"", b"x", random.randbytes(300), H.pack(M, 4, 1, 2**32 - 1) + struct.pack("<BBBh", 9, 9, 9, 9) + b"\xff" * (S.size - 5), H.pack(M, 5, 0, 0) + b"\xff" * HIT.size, H.pack(M, 6, 0, 0) + b"\x7f" * AIR.size, H.pack(M, 4, 200, 5) + b"\0" * 20]), peer)
    time.sleep(.005)
if peer and me is not None: send(7, token)
print("packets by type", got, "bad sent", bad, "names", names); print("state rate %.1f/s" % (got.get(4, 0) / secs), "last", last and [round(v, 1) for v in last[4:7]], "weather", weather); print("sizes", H.size, S.size, HIT.size, AIR.size)
