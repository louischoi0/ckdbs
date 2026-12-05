import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(B+rep+'/collect.json'))
ee=c['engine_end']; es=c['engine_start']
ms={(r[0],r[1]):r[2] for r in es['meta']}
secs=sorted(set(r[0] for r in ee['meta']))
print(secs)
for r in ee['meta']:
    k=(r[0],r[1])
    if r[0] in ('pool','contention','retire','btree','frame','latch','page','heap','stats') or 'pool' in r[1] or 'contention' in r[1] or 'frame' in r[1]:
        a=ms.get(k)
        try:
            print(k,int(r[2])-int(a))
        except Exception:
            print(k,a,r[2])
