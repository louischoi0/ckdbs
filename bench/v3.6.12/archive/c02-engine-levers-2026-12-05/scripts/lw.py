import json,sys,collections,statistics
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(R+rep+'/collect.json'))
e=c['engine_end']
lw=e['lock_waits']
print('rows',len(lw),'seq range',min(r[0] for r in lw),max(r[0] for r in lw))
by=collections.defaultdict(list)
for r in lw: by[(r[6],r[3],r[4],r[5])].append(r[2])
for k,v in sorted(by.items(),key=lambda kv:-len(kv[1])):
    v.sort()
    q=lambda p:v[min(len(v)-1,int(p*len(v)))]
    print(k,'n',len(v),'mean',round(sum(v)/len(v),1),'p10',q(.1),'p25',q(.25),'p50',q(.5),'p75',q(.75),'p90',q(.9),'p99',q(.99),'max',v[-1])
# histogram for warehouse
v=sorted(x for (k,vals) in by.items() if k[0]==4000 for x in vals)
edges=[0,10,20,50,100,150,200,300,400,500,700,1000,1500,2000,3000,5000,10000,10**9]
tot=sum(v)
for a,b in zip(edges,edges[1:]):
    s=[x for x in v if a<=x<b]
    print('wh [%d,%d) n %d (%.1f%%) time %.1f%%'%(a,b,len(s),100*len(s)/len(v),100*sum(s)/tot))
cores=collections.Counter(r[1] for r in lw)
print(cores)
# sequences per core: ring per core?
