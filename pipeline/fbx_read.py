"""Reads what we need from a binary FBX: mesh corners, UVs, material per polygon and bone positions."""
import struct, zlib, numpy as np
def read(path):
    d = open(path, "rb").read(); v = struct.unpack_from("<I", d, 23)[0]; big = v >= 7500; H = struct.Struct("<QQQB" if big else "<IIIB")
    def node(o):
        end, n, pl, nl = H.unpack_from(d, o); o += H.size
        if end == 0: return None, o
        nm = d[o:o + nl].decode("latin1"); o += nl; P = []
        for _ in range(n):
            t = chr(d[o]); o += 1
            if t in "YCIFDL": f = {"Y": "<h", "C": "<b", "I": "<i", "F": "<f", "D": "<d", "L": "<q"}[t]; P.append(struct.unpack_from(f, d, o)[0]); o += struct.calcsize(f)
            elif t in "SR": k = struct.unpack_from("<I", d, o)[0]; P.append(d[o + 4:o + 4 + k]); o += 4 + k
            else: a, e, c = struct.unpack_from("<III", d, o); o += 12; b = d[o:o + c]; o += c; P.append(np.frombuffer(zlib.decompress(b) if e else b, {"f": "<f4", "d": "<f8", "i": "<i4", "l": "<i8", "b": "u1"}[t]))
        C = []
        while o < end:
            q, o = node(o)
            if q is None: break
            C.append(q)
        return (nm, P, C), end
    o = 27; R = []
    while o < len(d):
        q, o = node(o)
        if q is None: break
        R.append(q)
    return R
def kid(n, k): return next((c for c in n[2] if c[0] == k), None)
def props(n):
    p = kid(n, "Properties70"); return {c[1][0].decode("latin1"): c[1][4:] for c in p[2]} if p else {}
