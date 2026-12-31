import json,sys,itertools,random
from statistics import mean,median
rows=json.load(open(sys.argv[1])); new=sys.argv[2]; olds=sys.argv[3].split(',')
def p(a,b,sign):
    d=(mean(a)-mean(b))*sign; al=a+b; n=len(a); T=sum(al); hit=tot=0
    k=len(b)
    for c in itertools.combinations(range(len(al)),n):
        s=sum(al[i] for i in c); tot+=1; hit+=((s/n-(T-s)/k)*sign>=d-1e-9)
        if tot>=400000: break
    return hit/tot
def mc(a,b,sign,N=100000):
    random.seed(1); d=(mean(a)-mean(b))*sign; al=a+b; h=0
    for _ in range(N):
        random.shuffle(al); h+=(mean(al[:len(a)])-mean(al[len(a):]))*sign>=d-1e-9
    return h/N
for cfg in dict.fromkeys(r['config'] for r in rows):
    m=[r for r in rows if r['config']==cfg]
    ms={'tps':(lambda r:r['tps'],-1),'cpu':(lambda r:r['cpu_us_op'],1)}
    for w in m[0]['lat']:
        if w!='delivery':
            for q in ('p50','p95','p99'): ms[w+' '+q]=(lambda r,w=w,q=q:r['lat'][w][q],1)
    for k,(f,s) in ms.items():
        a=[f(r) for r in m if r['arm']==new]; b=[f(r) for r in m if r['arm'] in olds]
        P=(p if len(a)+len(b)<=16 else mc)(a,b,s)
        print(f"{cfg} {k:18} base {mean(b):10,.1f} [{min(b):,.0f}-{max(b):,.0f}] med {median(b):,.0f} | {new} {mean(a):10,.1f} [{min(a):,.0f}-{max(a):,.0f}] med {median(a):,.0f} | {100*(mean(a)/mean(b)-1):+.1f} % mean {100*(median(a)/median(b)-1):+.1f} % med | p worse {P:.3f}")
