import json,sys,collections
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
s=d['engine_start'];e=d['engine_end']
ms={(r[0],r[1]):r[2] for r in s['meta']}
secs=collections.OrderedDict()
for r in e['meta']:
    secs.setdefault(r[0],[]).append(r)
for sec,rows in secs.items():
    print('##',sec,len(rows))
    if sec in sys.argv[2:] or 'ALL' in sys.argv[2:]:
        for r in rows:
            a=ms.get((r[0],r[1]))
            try:
                dv=int(r[2])-int(a)
            except Exception:
                dv=None
            print('   ',r[1],r[2],'| start',a,'| delta',dv)
