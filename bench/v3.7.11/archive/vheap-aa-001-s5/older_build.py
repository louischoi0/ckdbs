"""What an older build answers a log that holds VARHEAP_REFILL: the S5 server
fills slots and is killed, S4's server mounts a copy, then S5's mounts another."""
import os, shutil, signal, subprocess, sys, time, re
W="/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-vheap-aa-001"
sys.path.insert(0, W+"/tools"); import kwp
H=os.path.expanduser("~/bench-runs/vheap-aa-001/")
NEW,OLD=H+"s5/kds_server",H+"s4/kds_server_r2"
D=H+"s5/older"; shutil.rmtree(D,ignore_errors=True); os.makedirs(D+"/v")
open(D+"/kds.conf","w").write("port = 25511\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 4096\ncores = 1\ncheckpoint_interval_ms = 0\n")
def start(b,v,log):
    p=subprocess.Popen([b,f"{D}/{v}/p.db","--config",D+"/kds.conf","--log-dir",f"{D}/{v}"],stdout=open(D+"/"+log,"w"),stderr=subprocess.STDOUT)
    for _ in range(200):
        try: return p,kwp.Connection("127.0.0.1",25511,timeout=60)
        except OSError:
            if p.poll() is not None: return p,None
            time.sleep(.1)
def text(c,q):
    f,rows,_,_=c.execute(q); return [[kwp.render_value(a,b) for a,b in zip(f,r)] for r in rows]
p,c=start(NEW,"v","new.out")
c.execute("CREATE TABLE t (id int64, s varchar(16)) BTREE")
for i in range(1,11): c.execute(f"INSERT INTO t VALUES ({i}, '{'o'*3000}')")
for i in range(1,11,2): c.execute(f"UPDATE t SET s = 'in' WHERE id = {i}")
time.sleep(1)
for i in range(11,16): c.execute(f"INSERT INTO t VALUES ({i}, '{'n'*3000}')")
m=str(text(c,"SHOW META")); print("filled", re.findall(r"varheap_slots_filled\D+(\d+)",m))
p.send_signal(signal.SIGKILL); p.wait()   # the pid this script started
for v in ("old","new"): shutil.copytree(D+"/v",D+"/"+v)
p,c=start(OLD,"old","old.out"); print("S4's build:", "mounted" if c else f"exit {p.returncode}")
if c: p.terminate(); p.wait()
print("\n".join(l for l in open(D+"/old.out").read().splitlines() if "applier" in l or "redo" in l)[-600:])
os.system(f"grep -rh applier {D}/old | tail -2 | cut -c1-400")
p,c=start(NEW,"new","new2.out")
rows=text(c,"SELECT id, s FROM t ORDER BY id"); print("S5's build:",len(rows),[(r[0],r[1][0],len(r[1])) for r in rows if int(r[0])>10])
p.terminate(); p.wait()
