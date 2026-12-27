import json,sys,urllib.parse,urllib.request,re,os
from concurrent.futures import ThreadPoolExecutor as TP
UA={'User-Agent':'geo-tile-pipeline/0.1'}; out=sys.argv[1]
def raw(u): return urllib.request.urlopen(urllib.request.Request(u,None,UA),timeout=40).read()
def get(u):
    try: return json.loads(raw(u))
    except Exception as e: return {'err':str(e)[:160]}
C='https://commons.wikimedia.org/w/api.php?'; L=json.load(open(out+'/commons.json',encoding='utf-8')); have={x['title'] for x in L}
for q in ('Næstved gade','Næstved Ringstedgade','Næstved Østergade','Næstved Jernbanegade','Næstved villa','Næstved parcelhus','Næstved Riddergade','Næstved Sct. Peders Kirke','Næstved Sct. Mortens Kirke','Næstved Købmagergade','Fensmark','Næstved boligblok'):
    r=get(C+urllib.parse.urlencode(dict(action='query',format='json',generator='search',gsrsearch=q+' filetype:bitmap',gsrlimit=25,gsrnamespace=6,prop='imageinfo',iiprop='url|extmetadata|size',iiurlwidth=900)))
    for p in r.get('query',{}).get('pages',{}).values():
        if p['title'] in have or 'imageinfo' not in p: continue
        i=p['imageinfo'][0]; m=i['extmetadata']; g=lambda k:re.sub('<[^>]+>','',m.get(k,{}).get('value','')).strip(); have.add(p['title']); L.append(dict(title=p['title'],url=i.get('thumburl'),page=i['descriptionurl'],lic=g('LicenseShortName'),author=g('Artist')[:80],date=g('DateTimeOriginal')[:10],w=i['width'],h=i['height'],q=q))
json.dump(L,open(out+'/commons.json','w',encoding='utf-8'),ensure_ascii=False,indent=1)
bad=re.compile(r'DSB|Dsb|dsb|altar|font|bowl|Catalina|Babymodel|-i-|Bahnhof|railway|coin|portrait|K 582',re.I); good=[x for x in L if not bad.search(x['title']) and x['url']]; print(len(L),'total,',len(good),'kept'); [print(x['title'][5:75]) for x in L if 'q' in x]
def dl(x):
    f=out+'/'+re.sub(r'[^\w.-]+','_',x['title'][5:]).encode('ascii','ignore').decode()[-80:]
    if not os.path.exists(f):
        try: open(f,'wb').write(raw(x['url']))
        except Exception as e: return str(e)[:80]
    x['file']=f; return 'ok'
from collections import Counter
print(Counter(TP(2).map(dl,good))); json.dump(good,open(out+'/kept.json','w',encoding='utf-8'),ensure_ascii=False,indent=1)
for u in ('https://api.kartaview.org/2.0/photo/?lat=55.23&lng=11.76&radius=3000&itemsPerPage=20',): print('KartaView',str(get(u))[:600])
