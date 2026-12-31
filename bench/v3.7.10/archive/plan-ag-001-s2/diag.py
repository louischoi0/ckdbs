# the EXISTS cell alone, after its sibling, and after the first group: which side moves, and what the CPU counts
import os,sys,time,signal,subprocess
B="/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ag-001/bench/v3.7.10/archive/"
sys.path.insert(0,B+"plan-ag-001-s2"); sys.path.insert(0,B+"plan-ag-001-s0")
import entry_ab as e, index_step_probe as probe
os.sched_setaffinity(0,{4})
d=sys.argv[1]; os.makedirs(d); servers=dict(a.split("=") for a in sys.argv[2:])
up={}
for i,(n,s) in enumerate(servers.items()):
    up[n]=probe.start(s,f"{d}/{n}",15970+i); probe.load(up[n][1],200000); os.kill(up[n][0].pid,signal.SIGSTOP)
G=e.ab.CELLS[-1]; KEEP=G[1][1][1]; DROP=G[1][0][1]
def timed(p,c,sql,s):
    us=[];end=time.perf_counter()+s
    while time.perf_counter()<end:
        b=time.perf_counter();c.execute(sql);us.append((time.perf_counter()-b)*1e6)
    us.sort();return us[len(us)//2]
def rnd(tag,perf=False):
    out=[]
    for k in range(4):
        for n in (list(up) if k%2==0 else list(up)[::-1]):
            p,c=up[n];os.kill(p.pid,signal.SIGCONT)
            for _ in range(3): c.execute(KEEP)
            out.append((n,timed(p,c,KEEP,0.15)));os.kill(p.pid,signal.SIGSTOP)
    print(tag,{n:[round(v) for m,v in out if m==n] for n in up},flush=True)
def on(f):
    for n,(p,c) in up.items(): os.kill(p.pid,signal.SIGCONT);f(n,p,c);os.kill(p.pid,signal.SIGSTOP)
try:
    on(lambda n,p,c:c.execute(G[0])); rnd("alone")
    on(lambda n,p,c:[c.execute(DROP) for _ in range(5)]); rnd("after its sibling")
    on(lambda n,p,c:c.execute("DROP INDEX x"))
    def g1(n,p,c):
        for ddl,cells in e.ab.CELLS[:-1]:
            c.execute(ddl)
            for _,q in cells:
                for _ in range(20): c.execute(q)
            c.execute("DROP INDEX x")
    on(g1); on(lambda n,p,c:c.execute(G[0])); rnd("after every group")
    def perf(n,p,c):
        q=subprocess.Popen(["perf","stat","-e","instructions:u,cycles:u,branch-misses:u,L1-dcache-load-misses:u,dTLB-load-misses:u","-p",str(p.pid),"-x",","],stderr=subprocess.PIPE,text=True)
        time.sleep(.3);t=time.perf_counter();k=0
        while time.perf_counter()-t<1: c.execute(KEEP);k+=1
        q.send_signal(signal.SIGINT);r=q.communicate()[1]
        print(n,k,[(l.split(",")[2],round(int(l.split(",")[0])/k)) for l in r.splitlines() if l and l.split(",")[0].isdigit()],flush=True)
    on(perf)
finally:
    for p,c in up.values(): os.kill(p.pid,signal.SIGCONT);p.terminate();p.wait(60)
