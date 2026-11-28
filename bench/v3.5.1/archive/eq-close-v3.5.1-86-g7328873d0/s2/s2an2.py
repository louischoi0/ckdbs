import sys,collections,io,contextlib
sys.argv=['x','s2']
with contextlib.redirect_stdout(io.StringIO()):
    import importlib.util
    spec=importlib.util.spec_from_file_location('s2an','/home/ukjin/eq-close-run/s2an.py'); m=importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
ev=m.ev; w={n:(a,b) for n,a,b in m.w}
a,b=w['mix']
# batches on the reactor tid in mix: segments per batch by 2 s bucket, with rolls (fsync) marked
E=[e for e in ev if e[0]>=a]
cur=None; out=[]
for e in E:
    if e[2]=='fdatasync':
        if cur is None or e[3] in [x[3] for x in cur]:
            if cur: out.append(cur)
            cur=[e]
        else: cur.append(e)
if cur: out.append(cur)
buck=collections.defaultdict(list)
for c in out: buck[int((c[0][0]-a)//2)].append(len(c))
for k in sorted(buck):
    v=buck[k]; print('t+%2ds batches %5d segs/batch mean %.2f min %d max %d'%(k*2,len(v),sum(v)/len(v),min(v),max(v)))
print('mix window length s',max(e[0] for e in E)-a)
print('fsync (segment creation) calls in mix',sum(1 for e in E if e[2]=='fsync'),'durations us',sorted(round(e[6]) for e in E if e[2]=='fsync')[:3],'...',sorted(round(e[6]) for e in E if e[2]=='fsync')[-3:])
# rolls inside each alone phase
for n in ['new-order','payment','order-status','delivery','stock-level']:
    aa,bb=w[n]; print(n,'fsync calls',sum(1 for e in ev if aa<=e[0]<bb and e[2]=='fsync'),'.tmp pwrites',sum(1 for e in ev if aa<=e[0]<bb and e[2]=='pwrite64' and e[3].endswith('.tmp')))
# mix: syncs per commit by kind is not separable; overlap of writer-thread syncs with reactor syncs
tids=collections.Counter(e[1] for e in E if e[2]=='fdatasync'); print('fdatasync by tid',dict(tids))
