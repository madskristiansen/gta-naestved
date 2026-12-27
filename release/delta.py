"""Differences between two releases. Files are cut where their own bytes say so, so pieces are found again even when they have moved.
index(files) remembers what a release looked like; make(old index, new files, out) writes a patch holding only what the old release lacks.
Patch file: "DKP1", length of the header, header (JSON), then the new bytes as zlib blocks of 1 MiB (each preceded by packed and unpacked length)."""
import hashlib, json, struct, zlib, numpy as np
def cuts(b, bits, small, big):
    """Ends of the pieces: a cut falls where a hash of the last 8 bytes happens to end in zeros."""
    n = len(b); C = []
    for s in range(0, max(1, n - 7), 1 << 24):   # 16 MiB at a time keeps memory low
        e = min(n, s + (1 << 24) + 7); a = np.frombuffer(b, np.uint8, e - s, s)
        for k in range(8):
            q = (len(a) - k) // 8
            if q > 0: v = np.frombuffer(a[k:k + q * 8].tobytes(), "<u8") * np.uint64(0x9E3779B97F4A7C15); i = np.nonzero((v >> np.uint64(64 - bits)) == 0)[0]; C.append(i * 8 + k + 8 + s)
    C = np.unique(np.concatenate(C)) if C else []; out = []; p = 0
    for c in C:
        c = int(c)
        if c - p < small: continue
        while c - p > big: p += big; out.append(p)
        if c - p >= small: out.append(c); p = c
    while n - p > big: p += big; out.append(p)
    if p < n: out.append(n)
    return out
def pieces(b, name):
    fine = name.endswith(".exe"); p = 0; v = memoryview(b)
    for c in cuts(b, 6 if fine else 11, 32 if fine else 512, 1024 if fine else 65536): yield p, c - p, hashlib.blake2b(v[p:c], digest_size=10).digest(); p = c
def shifted(a, b):
    """For programs: nearly everything is still there but moved a little, and the addresses inside have changed. Lines old a and new b up by pieces that occur once in
    each and returns ops (old position, length; -1 for new material) plus the byte-wise differences, which are almost all zero."""
    def once(x):
        c = np.array([0] + cuts(x, 6, 32, 1024)); v = memoryview(x); h = np.frombuffer(b"".join(hashlib.blake2b(v[i:j], digest_size=8).digest() for i, j in zip(c[:-1].tolist(), c[1:].tolist())), "<u8"); u, i, n = np.unique(h, return_index=True, return_counts=True); k = n == 1; return u[k], c[:-1][i[k]], np.diff(c)[i[k]]
    ha, oa, _ = once(a); hb, ob, lb = once(b); _, i, j = np.intersect1d(ha, hb, assume_unique=True, return_indices=True); o = np.argsort(ob[j]); n, q, l = ob[j][o], oa[i][o], lb[j][o]; A, B = np.frombuffer(a, np.uint8), np.frombuffer(b, np.uint8)
    for _ in range(3): d = q - n; k = np.ones(len(d), bool); k[1:-1] = (d[1:-1] == d[:-2]) | (d[1:-1] == d[2:]); n, q, l = n[k], q[k], l[k]   # lone matches are chance
    if not len(n): return [[-1, len(b)]], bytes(b)
    d = q - n; g = np.concatenate([[0], np.nonzero(np.diff(d))[0] + 1]); e = np.concatenate([g[1:] - 1, [len(d) - 1]]); S = []; pos = 0   # stretches with one and the same shift
    for z in range(len(g)):
        D = int(d[g[z]]); end = int(n[e[z]] + l[e[z]])
        if z + 1 == len(g): stop = len(b)
        else:   # the border between two shifts goes where most bytes agree
            lo, hi, D2 = end, int(n[g[z + 1]]), int(d[g[z + 1]]); stop = lo
            if hi > lo: x = np.arange(lo, hi); f = (A[np.clip(x + D, 0, len(A) - 1)] == B[lo:hi]).astype(np.int32); r = (A[np.clip(x + D2, 0, len(A) - 1)] == B[lo:hi]).astype(np.int32); stop = lo + int(np.argmax(np.concatenate([[0], np.cumsum(f)]) + np.concatenate([np.cumsum(r[::-1])[::-1], [0]])))
        if stop > pos: S.append((pos, stop, D)); pos = stop
    out = B.copy(); ops = []
    for s, t, D in S:
        for u in range(s, t, 4096):   # poor stretches are stored as they are
            w = min(t, u + 4096); ok = u + D >= 0 and w + D <= len(A) and (A[u + D:w + D] == B[u:w]).mean() > .35; v = u + D if ok else -1
            if ok: out[u:w] = B[u:w] - A[u + D:w + D]
            if ops and (ops[-1][0] < 0 and v < 0 or ops[-1][0] >= 0 and v == ops[-1][0] + ops[-1][1]): ops[-1][1] += w - u
            else: ops.append([v, w - u])
    return ops, out.tobytes()
def index(files, to):
    names, sha, H, F, O, L = [], [], [], [], [], []
    for i, (a, p) in enumerate(files):
        b = p.read_bytes(); names.append(a); sha.append(hashlib.sha256(b).hexdigest())
        for o, l, h in pieces(b, a): H.append(h); F.append(i); O.append(o); L.append(l)
    np.savez_compressed(to, names=np.array(names), sha=np.array(sha), h=np.frombuffer(b"".join(H), "V10"), f=np.array(F, "u4"), o=np.array(O, "u8"), l=np.array(L, "u4"))
def make(old, files, to, prog=None):
    """prog: the old program file, for shifted(). Returns the list of files the patch builds, with their checksums."""
    d = np.load(old); names = [str(x) for x in d["names"]]; sha = dict(zip(names, map(str, d["sha"]))); at = {}
    for h, f, o, l in zip(d["h"].tolist(), d["f"].tolist(), d["o"].tolist(), d["l"].tolist()): at.setdefault(bytes(h), (f, o, l))
    out, data = [], bytearray()
    for a, p in files:
        b = p.read_bytes(); s = hashlib.sha256(b).hexdigest()
        if sha.get(a) == s: continue
        if prog and a.endswith("/Denmark.exe") and a in names:
            q, x = shifted(prog.read_bytes(), b); k = names.index(a); data += x; out.append(dict(p=a, size=len(b), sha1=hashlib.sha1(b).hexdigest(), sha256=s, add=1, ops=[v for o, l in q for v in (k if o >= 0 else -1, max(o, 0), l)])); continue
        ops = []; last = None
        for o, l, h in pieces(b, a):
            m = at.get(h)
            if m and m[2] == l:
                if last and last[0] == m[0] and last[1] + last[2] == m[1]: last[2] += l
                else: last = [m[0], m[1], l]; ops.append(last)
            elif last and last[0] < 0: last[2] += l; data += b[o:o + l]
            else: last = [-1, 0, l]; ops.append(last); data += b[o:o + l]
        out.append(dict(p=a, size=len(b), sha1=hashlib.sha1(b).hexdigest(), sha256=s, ops=[x for q in ops for x in q]))
    head = json.dumps(dict(old=names, files=[{k: v for k, v in f.items() if k != "sha256"} for f in out]), separators=(",", ":")).encode(); hz = zlib.compress(head, 9)
    with open(to, "wb") as f:
        f.write(b"DKP1" + struct.pack("<II", len(hz), len(head)) + hz)
        for i in range(0, len(data), 1 << 20): z = zlib.compress(bytes(data[i:i + (1 << 20)]), 9); f.write(struct.pack("<II", len(z), min(1 << 20, len(data) - i)) + z)
    return [dict(p=f["p"], size=f["size"], sha256=f["sha256"]) for f in out]
