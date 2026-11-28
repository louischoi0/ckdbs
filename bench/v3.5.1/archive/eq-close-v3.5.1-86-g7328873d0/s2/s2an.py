import re,json,sys,collections,statistics as S
out=sys.argv[1]
tr=json.load(open(out+'/trans-t.json')); J=json.load(open(out+'/s5-t.json'))
ph={p['name']:p for p in J['phases']}
# windows from transitions: phase name start -> next start
w=[]
for i,(t,s) in enumerate(tr):
    if s: n=s.split()[-1]; w.append((n,t,tr[i+1][0] if i+1<len(tr) else 1e18))
# the last phase (mix) window ends at the last strace line
rx=re.compile(r'^(\d+) (\d+\.\d+) (\w+)\((\d+)<([^>]*)>(?:, ""\.\.\., (\d+), (\d+))?[^=]*= (-?\d+) <([\d.]+)>')
ev=[]
for l in open(out+'/strace-t.txt'):
    m=rx.match(l)
    if not m: continue
    tid,t,call,fd,path,cnt,off,ret,dur=m.groups()
    ev.append((float(t),int(tid),call,path.split('/')[-1],int(cnt or 0),int(ret),float(dur)*1e6))
ev.sort()
def pct(xs,p):
    xs=sorted(xs);
    if not xs: return 0
    return xs[min(len(xs)-1,int(round(p/100*(len(xs)-1))))]
def wins(name):
    return [(a,b) for n,a,b in w if n==name]
def analyse(name,commits):
    (a,b),=wins(name)
    E=[e for e in ev if a<=e[0]<b]
    # batches: per tid consecutive fdatasync until fd repeats
    cur={}; batches=[]
    bytes_between=0
    wal_pw=[e for e in E if e[2]=='pwrite64' and e[3].startswith('wal-')]
    data_pw=[e for e in E if e[2]=='pwrite64' and e[3]=='kds.db']
    fs=[e for e in E if e[2] in('fdatasync','fsync')]
    for e in E:
        if e[2]!='fdatasync':
            continue
        tid=e[1]; c=cur.get(tid)
        if c is None or e[3] in [x[3] for x in c]:
            if c: batches.append((tid,c))
            cur[tid]=[e]
        else: c.append(e)
    for tid,c in cur.items(): batches.append((tid,c))
    batches.sort(key=lambda x:x[1][0][0])
    nseg=[len(c) for _,c in batches]
    bdur=[sum(x[6] for x in c) for _,c in batches]
    cdur=[x[6] for _,c in batches for x in c]
    tails=[c[-1][6] for _,c in batches]
    rest=[sum(x[6] for x in c[:-1]) for _,c in batches]
    wins_tid=collections.Counter(t for t,_ in batches)
    walb=sum(e[4] for e in wal_pw)
    r=dict(phase=name,wall_s=b-a,commits=commits,batches=len(batches),batches_per_commit=len(batches)/commits,
      fdatasync_calls=len([e for e in fs if e[2]=='fdatasync']),fdatasync_per_commit=len([e for e in fs if e[2]=='fdatasync'])/commits,
      fsync_calls=len([e for e in fs if e[2]=='fsync']),
      segs_per_batch_mean=S.mean(nseg) if nseg else 0,segs_min=min(nseg,default=0),segs_max=max(nseg,default=0),
      batch_us=[round(pct(bdur,p),1) for p in(0,25,50,95,99)],batch_mean=S.mean(bdur) if bdur else 0,
      call_us=[round(pct(cdur,p),1) for p in(0,25,50,95,99)],call_mean=S.mean(cdur) if cdur else 0,
      tail_us_mean=S.mean(tails) if tails else 0,rest_us_mean=S.mean(rest) if rest else 0,
      batches_by_tid=dict(wins_tid),wal_pwrites=len(wal_pw),wal_bytes=walb,wal_bytes_per_commit=walb/commits,
      wal_bytes_per_batch=walb/max(1,len(batches)),wal_pw_per_commit=len(wal_pw)/commits,data_pwrites=len(data_pw),data_bytes=sum(e[4] for e in data_pw),
      sync_us_per_commit=sum(bdur)/commits)
    return r
rows=[]
for name in ['payment','order-status','stock-level','new-order','delivery','mix']:
    p=ph[name]
    n=p['latency']['ops']
    # commits: payment/new-order/delivery write; read ones are no-write ends
    rows.append(analyse(name,n))
for r in rows: print(json.dumps(r))
