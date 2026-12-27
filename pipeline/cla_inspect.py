"""Lists parts of the CLA glTF in world space (metres as stored)."""
import json,sys,numpy as np
d=sys.argv[1]; g=json.load(open(d+'/scene.gltf')); b=open(d+'/scene.bin','rb').read()
CT={5120:'i1',5121:'u1',5122:'i2',5123:'u2',5125:'u4',5126:'f4'}; NC={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}
def acc(i):
    a=g['accessors'][i]; v=g['bufferViews'][a['bufferView']]; o=v.get('byteOffset',0)+a.get('byteOffset',0); n=NC[a['type']]; t=np.dtype('<'+CT[a['componentType']]); s=v.get('byteStride',0) or t.itemsize*n
    return np.ndarray((a['count'],n),t,b,o,(s,t.itemsize)).copy()
def mat(n):
    if 'matrix' in n: return np.array(n['matrix'],float).reshape(4,4).T
    M=np.eye(4); x,y,z,w=n.get('rotation',[0,0,0,1]); M[:3,:3]=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])@np.diag(n.get('scale',[1,1,1])); M[:3,3]=n.get('translation',[0,0,0]); return M
P=[]
def walk(i,M,path):
    n=g['nodes'][i]; M=M@mat(n); path=path+[n.get('name','')]
    if 'mesh' in n:
        for p in g['meshes'][n['mesh']]['primitives']: P.append((path,M,p))
    for c in n.get('children',[]): walk(c,M,path)
if __name__=='__main__':
    for r in g['scenes'][g.get('scene',0)]['nodes']: walk(r,np.eye(4),[])
    lo=np.full(3,1e9); hi=-lo; tot=0
    for path,M,p in P:
        v=acc(p['attributes']['POSITION'])@M[:3,:3].T+M[:3,3]; t=g['accessors'][p['indices']]['count']//3; tot+=t; lo=np.minimum(lo,v.min(0)); hi=np.maximum(hi,v.max(0)); m=g['materials'][p['material']]['name']
        print(f"{'/'.join(path[-2:])[:44]:44} {m[:26]:26} {t:7} c={np.round((v.min(0)+v.max(0))/2,2)} s={np.round(v.max(0)-v.min(0),2)} {'uv' if 'TEXCOORD_0' in p['attributes'] else ''}")
    print('TOTAL',tot,lo,hi,hi-lo); print()
    for m in g['materials']: q=m.get('pbrMetallicRoughness',{}); print(m['name'][:30],[round(x,2) for x in q.get('baseColorFactor',[1]*4)],q.get('metallicFactor',1),q.get('roughnessFactor',1),m.get('alphaMode',''),'tex' if 'baseColorTexture' in q else '')
