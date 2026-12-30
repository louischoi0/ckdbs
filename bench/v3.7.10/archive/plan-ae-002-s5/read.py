"""The rule of rule.md over a result file: python3 read.py F.json worse_rounds pair..."""
import json,sys,statistics as S
rows=json.load(open(sys.argv[1])); need=int(sys.argv[2]); pairs=[p.split('/') for p in sys.argv[3:]]
for cfg in dict.fromkeys(r['config'] for r in rows):
    mine=[r for r in rows if r['config']==cfg]
    ms={'tps':(lambda r:r['tps'],1)}
    for w in mine[0]['lat']:
        if w=='delivery': continue
        for p in ('p50','p99'): ms[w+' '+p]=(lambda r,w=w,p=p:r['lat'][w][p],-1)
    ms['cpu us/op']=(lambda r:r['cpu_us_op'],-1)
    for m,(f,sign) in ms.items():
        v={a:[f(r) for r in sorted(mine,key=lambda r:r['round']) if r['arm']==a] for a in dict.fromkeys(r['arm'] for r in mine)}
        line=f"{cfg} {m:20} "+"  ".join(f"{a} {S.mean(x):,.1f}[{min(x):,.0f}-{max(x):,.0f}]" for a,x in v.items())
        print(line)
        for a,b in pairs:
            if a not in v or b not in v: continue
            A,B=v[a],v[b]; worse=sum((x-y)*sign<0 for x,y in zip(A,B)); mean=S.mean(A)
            out='' 
            if (mean<min(B) if sign>0 else mean>max(B)): out='WORSE OUTSIDE'
            elif (mean>max(B) if sign>0 else mean<min(B)): out='better outside'
            if worse>=need: out+=' WORSE BY ROUNDS'
            print(f"      {a}/{b}: {100*(mean/S.mean(B)-1):+.1f} % mean, {100*(S.median(A)/S.median(B)-1):+.1f} % median, worse in {worse} of {len(A)} {out}")
