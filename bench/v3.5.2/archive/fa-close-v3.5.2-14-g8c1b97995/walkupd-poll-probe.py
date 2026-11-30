import sys, os, time, re
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/tools")
import bn_census as bn, kwp
import argparse
a = argparse.Namespace(workdir="/home/ukjin/bench-runs/fa/close/work", pin_server=sys.argv[3], cores=int(sys.argv[2]), durability="relaxed", reactor_cpus=sys.argv[3] if int(sys.argv[2])>1 else None)
os.sched_setaffinity(0, {4})
srv = bn.Server(a, "probe", sys.argv[1], 17660, "p")
c = srv.conn
bn.must(c, "CREATE TABLE t (id int64, k int64, w int64) BTREE", "CREATE")
for lo in range(1, 60001, 500):
    bn.must(c, "INSERT INTO t VALUES " + ",".join(f"({i},{i},{i})" for i in range(lo, lo+500)), "INSERT")
time.sleep(1)
def y():
    f, rows, t, _ = c.execute("SELECT * FROM sys.meta")
    names = [x["name"] for x in f]
    out = {}
    for r in rows:
        d = dict(zip(names, r))
        txt = " ".join(str(v) for v in r)
        out.setdefault("rows", []).append(r)
    return f, rows
f, rows = y()
print([x["name"] for x in f])
for r in rows:
    s = " ".join(v.decode() if isinstance(v, bytes) else str(v) for v in r)
    pass
n0 = [r for r in rows if b"yield" in b" ".join(v if isinstance(v, bytes) else str(v).encode() for v in r)]
for i in range(200): c.execute("UPDATE t SET w = w WHERE w = -1")
f, rows2 = y()
for r in rows2:
    s = " ".join(v.decode() if isinstance(v, bytes) else str(v) for v in r)
    pass
d0={(r[0],r[1]):r[2] for r in rows}
d1={(r[0],r[1]):r[2] for r in rows2}
for k in d1:
    if d0.get(k)!=d1[k]: print(k, d0.get(k), d1[k])
srv.stop()
