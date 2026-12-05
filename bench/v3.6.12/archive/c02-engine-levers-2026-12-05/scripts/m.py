import json,sys,re
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]; pat=re.compile(sys.argv[2])
c=json.load(open(R+rep+'/collect.json'))
s={(r[0],r[1]):r[2] for r in c['engine_start']['meta']}
for r in c['engine_end']['meta']:
    k=(r[0],r[1])
    if not pat.search(r[0]+'.'+r[1]): continue
    a=s.get(k); b=r[2]
    try:
        d=float(b)-float(a)
        print('%-22s %-44s end %-16s delta %.0f'%(r[0],r[1],b,d))
    except Exception:
        print('%-22s %-44s end %s start %s'%(r[0],r[1],b,a))
