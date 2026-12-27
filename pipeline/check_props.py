"""Checks that no solid post or tree stands inside a carriageway. Usage: python check_props.py"""
import collections, glob, json, struct, zlib, gzip, os
import numpy as np
from shapely import STRtree, linestrings, points, LineString
R = '../data/world/'; cars = [e for e in json.load(gzip.open(R + 'regions/naestved/nav.json.gz'))['edges'] if e['car'] and e['c'] not in ('service', 'track')]; T = STRtree([LineString(e['p']) for e in cars]); K, XY, S = [], [], []
for f in glob.glob(R + 'tiles/*.dkt'):
    d = zlib.decompress(open(f, 'rb').read()[4:]); X, Y = map(int, os.path.basename(f)[:-4].split('_')); o = 8
    for _ in range(struct.unpack_from('<I', d, 4)[0]):
        t, l = d[o:o + 4].decode('latin1').strip('\0 '), struct.unpack_from('<I', d, o + 4)[0]
        if t == 'PRP':
            for q in json.loads(d[o + 8:o + 8 + l]):
                if q['k'].startswith('tree') or q['k'] in ('lamp', 'give_way', 'stop', 'traffic_signals', 'bus_stop', 'mast', 'bollard', 'bench', 'post_box', 'flagpole'): K.append('tree' if q['k'].startswith('tree') else q['k']); XY.append((q['x'] + X * 500, q['y'] + Y * 500)); S.append(q.get('src') or 'mapped')
        o += 8 + l
P = points(np.array(XY)); (i, j), dist = T.query_nearest(P, max_distance=15, return_distance=True); bad = {}
for a, b, m in zip(i, j, dist):
    if m < cars[b]['w'] / 2: bad[a] = (round(float(m), 1), cars[b]['w'] / 2, cars[b]['n'], cars[b]['c'])
print('checked', dict(collections.Counter(K))); print('inside carriageway', dict(collections.Counter((K[a], S[a]) for a in bad))); print([(K[a], *v) for a, v in list(bad.items())[:12]])
