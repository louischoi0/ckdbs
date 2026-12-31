"""One key, 32 sessions, each phase stamped on one clock; prints per 250 ms: ops and the median and p99 of each phase, handoff included."""
import sys, os, time, random, multiprocessing, statistics as st, argparse
sys.path.insert(0,'/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-txn-ac-001/tools')
import key_ab_001_close as ka, plan_ae_002_s1 as s1, txn_ac_001_close as T
from plan_ae_001_arms import fetch
mp=multiprocessing.get_context("fork")
R=os.path.expanduser('~/bench-runs/txn-ac-001-close/run')
def sess(shape,k,secs,gate,pipe):
    os.sched_setaffinity(0,{8+k%16}); c=s1.Client(s1.PORT); out=[]; gate.wait(); t0=time.perf_counter()
    while time.perf_counter()-t0<secs:
        p=[time.perf_counter()]
        def x(q): c.execute(q); p.append(time.perf_counter())
        x("BEGIN")
        if shape!='row': x("LOCK ADVISORY 7, 33")
        if shape=='row+1': pass
        x("SELECT n FROM c WHERE id = 33"+(" FOR UPDATE" if shape=='row' else ""))
        if shape=='row' : x("SELECT 1 FROM c WHERE id = 1")
        x("UPDATE c SET n = n + 1 WHERE id = 33"); x("COMMIT"); out.append(p)
    pipe.send(out)
def run(shape,extra,binary='B',n=32,secs=4):
    a=argparse.Namespace(a=R+'/server-A',b=R+'/server-B',workdir=R+'/work',only='x')
    with ka.server(a,'B',R+'/work/contend-B',4,65536,ka.NO_CHECKPOINT+extra) as s:
        g=mp.Barrier(n+1); ks=[]
        for k in range(n):
            h,t=mp.Pipe(False); p=mp.Process(target=sess,args=(shape,k,secs,g,t)); p.start(); ks.append((p,h))
        g.wait(); w0=s1.waits(s.conn); ops=[o for _,h in ks for o in h.recv()]; [p.join() for p,_ in ks]; w1=s1.waits(s.conn)
    li=1 if shape=='row' else 1
    ops.sort(key=lambda o:o[li+1])                       # by grant answer
    t0=ops[0][0]; bins={}
    for a_,b_ in zip(ops,ops[1:]):
        # commit's send to the next grant's answer; then the holder's own phases
        bins.setdefault(int((b_[2]-t0)/.25),[]).append([b_[2]-a_[-2]]+[b_[i+1]-b_[i] for i in range(2,len(b_)-1)])
    print(f"== {shape} {extra.strip()!r} n={n}: {len(ops)/secs:.0f} tps; us: handoff(commit sent->next grant) then",
          'read upd commit' if shape!='row' else 'read2 upd commit')
    for b in sorted(bins):
        v=bins[b]; print('  ',b,len(v),' '.join(f"{st.median(c)*1e6:.0f}/{sorted(c)[int(.95*len(c))]*1e6:.0f}/{st.mean(c)*1e6:.0f}" for c in zip(*v)))
    print('   waits us/op',{k[0]:(v[0]-w0.get(k,(0,0))[0],round((v[1]-w0.get(k,(0,0))[1])/len(ops),1)) for k,v in w1.items() if v!=w0.get(k)})
for spec in sys.argv[1:]:
    sh,_,ex=spec.partition(':'); run(sh,ex.replace(';','\n')+'\n' if ex else '')
