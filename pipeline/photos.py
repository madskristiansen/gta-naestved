"""Finds openly licensed photos of the region (town-wide) for reference. python photos.py <outdir>"""
import json,sys,urllib.parse,urllib.request,re
from concurrent.futures import ThreadPoolExecutor as TP
UA={'User-Agent':'geo-tile-pipeline/0.1'}
def get(u,d=None):
    try: return json.load(urllib.request.urlopen(urllib.request.Request(u,d,UA),timeout=30))
    except Exception as e: return {'err':str(e)[:200]}
out=sys.argv[1]; C='https://commons.wikimedia.org/w/api.php?'
pts=[(55.2300,11.7600),(55.2290,11.7680),(55.2450,11.7750),(55.2150,11.7550),(55.2350,11.7400),(55.2500,11.7500),(55.2100,11.7800)]
found={}
for r in TP(4).map(lambda p:get(C+urllib.parse.urlencode(dict(action='query',format='json',generator='geosearch',ggscoord=f'{p[0]}|{p[1]}',ggsradius=2500,ggslimit=200,ggsnamespace=6,prop='imageinfo|coordinates',iiprop='url|extmetadata|size',iiurlwidth=900,colimit=200))),pts):
    if 'err' in r: print(r); continue
    for q in r.get('query',{}).get('pages',{}).values():
        if 'imageinfo' in q: found[q['title']]=q
L=[]
for t,q in found.items():
    i=q['imageinfo'][0]; m=i['extmetadata']; g=lambda k:re.sub('<[^>]+>','',m.get(k,{}).get('value','')).strip(); c=(q.get('coordinates') or [{}])[0]; L.append(dict(title=t,url=i.get('thumburl'),page=i['descriptionurl'],lic=g('LicenseShortName'),author=g('Artist')[:80],date=g('DateTimeOriginal')[:10],lat=c.get('lat'),lon=c.get('lon'),w=i['width'],h=i['height']))
L.sort(key=lambda x:x['title']); json.dump(L,open(out+'/commons.json','w',encoding='utf-8'),ensure_ascii=False,indent=1); print('Commons',len(L)); [print(x['title'][5:80],'|',x['lic'],'|',x['date']) for x in L]
k=get('https://api.openstreetcam.org/2.0/photo/?'+urllib.parse.urlencode(dict(lat=55.2300,lng=11.7600,radius=3000,itemsPerPage=20))); print('KartaView',k.get('err') or (k.get('status'),len((k.get('result') or {}).get('data') or [])),str(k)[:500])
