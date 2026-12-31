"""`light3` and `updates` ran, from round 4 on, two arms twice a round (the driver's rotation by 2 over 4 arms).
Which arms shared rounds, and each contrast inside the rounds both arms ran, permuted inside the round."""
import json,sys,random,collections
from statistics import mean
R=json.load(open(sys.argv[1])); q=sys.argv[2] if len(sys.argv)>2 else 'p99'
C=collections.Counter(r['arm'] for r in R); print(dict(C))
by=collections.defaultdict(lambda: collections.defaultdict(list))
for r in R: by[r['round']][r['arm']].append(r['lat']['update'][q])
print([sorted((a[:1]+a[-1:],len(x)) for a,x in by[k].items()) for k in (0,4,5)])
def contrast(a,b):
    G=[(v[a],v[b]) for v in by.values() if a in v and b in v]
    d=lambda G:mean(mean(x)-mean(y) for x,y in G)
    o=d(G);random.seed(5);h=0;N=40000
    for _ in range(N):
        P=[]
        for x,y in G:
            z=x+y;random.shuffle(z);P.append((z[:len(x)],z[len(x):]))
        h+=d(P)>=o-1e-9
    base=mean(mean(y) for _,y in G)
    print(f"  {a} / {b}: {len(G)} shared rounds, {100*o/base:+.1f} %, p worse {h/N:.3f}")
arms=list(C)
for a in arms:
    for b in arms:
        if (a,b) in (('auto','manual'),('auto','base'),('auto','base2'),('endless','manual'),('endless','base'),('manual','base'),('manual','base2')): contrast(a,b)
