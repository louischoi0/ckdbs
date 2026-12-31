"""Instructions and cycles a statement, both binaries, one shape at a time (a diagnostic; perf stat on the server)."""
import sys,os,subprocess,random,time
W='/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ac-001/tools'; sys.path.insert(0,W)
import plan_ac_001_s4 as m, plan_ae_002_s1 as s1, dk_close
D=os.path.expanduser('~/bench-runs/plan-ac-001-s4'); N=20000
os.sched_setaffinity(0,{5}); sv={}
rec=len(sys.argv)>1
for i,a in enumerate(('base','new')):
    s1.PORT=15701+i
    s=sv[a]=s1.Server(f'{D}/bin/kds_{a}',None,f'{D}/w/i-{a}',1,16384,'',new=False); c=s.conn
    c.execute("CREATE TABLE t (id int64 PRIMARY KEY, v int64, k int64, n int64 NULL, w int64) BTREE"); c.execute("CREATE INDEX t_v ON t (v)")
    c.execute("CREATE TABLE u (id int64 PRIMARY KEY, w int64) BTREE")
    for at in range(1,20001,500):
        c.execute("INSERT INTO t VALUES "+", ".join(f"({j}, {j}, {j%100}, {j}, {j})" for j in range(at,at+500)))
        c.execute("INSERT INTO u VALUES "+", ".join(f"({j}, {j})" for j in range(at,at+500)))
    dk_close.pin(s.proc.pid,1+i)
try:
    for name,text in {**m.SHAPES,**m.OUTSIDE}.items():
        if name=='update' or (rec and name!='eight'): continue
        got={}
        for rep in range(2):
          for a,s in sv.items():
            rng=random.Random(7)
            q=[text.format(a=x,b=x+3) for x in (rng.randint(1,19990) for _ in range(N*(5 if rec else 1)))]
            cmd=(['perf','record','-q','-F','9999','-p',str(s.proc.pid),'-o',f'{D}/perf-{a}.data'] if rec else
                 ['perf','stat','-x',',','-e','instructions:u,cycles:u','-p',str(s.proc.pid)])
            p=subprocess.Popen(cmd,stderr=subprocess.PIPE,text=True); time.sleep(.3)
            for x in q: s.conn.drain(x)
            p.send_signal(2); err=p.communicate()[1]
            if not rec:
                v=[sum(float(l.split(',')[0]) for l in err.splitlines() if e in l and l[0].isdigit()) for e in ('instructions','cycles')]
                if not v[0]: print(err)
                got.setdefault(a,[]).append([round(x/N) for x in v])
        if not rec: print(name,got,flush=True)
finally:
    for s in sv.values(): s.stop()
