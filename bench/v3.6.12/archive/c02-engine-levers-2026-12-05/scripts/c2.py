import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
s=d['engine_start'];e=d['engine_end']
print('window_ns',d['window_ns'])
# commit_wait_spans
def idx(rows): 
    return {(r[0],r[1]):r[2:] for r in rows}
a=idx(s['commit_wait_spans']);b=idx(e['commit_wait_spans'])
names=sorted(set(k[1] for k in b))
print('span names',names)
for n in names:
    tot=[0]*3
    for k in b:
        if k[1]==n:
            va=a.get(k,[0,0,0]); vb=b[k]
            for i in range(len(vb)):
                if i<2: tot[i]+=(vb[i] or 0)-(va[i] or 0)
            tot[2]=max(tot[2], vb[2] or 0) if len(vb)>2 else 0
    print(n,tot, (tot[1]/tot[0] if tot[0] else None))
