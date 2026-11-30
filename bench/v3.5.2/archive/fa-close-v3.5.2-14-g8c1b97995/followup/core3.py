import sys, os, time, argparse
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/tools")
import bn_census as bn, kwp
B = "/home/ukjin/bench-runs/fa/close/bin/kds_server."
arm = sys.argv[1]
idle = float(sys.argv[2])
a = argparse.Namespace(workdir="/home/ukjin/bench-runs/fa/close/work", pin_server="1,2,3,5", cores=4,
                       durability="relaxed", reactor_cpus="1,2,3,5")
os.sched_setaffinity(0, {4})
srv = bn.Server(a, arm, B + arm, 17671, "c3")
c = srv.conn


def s(x):
    return x.decode() if isinstance(x, bytes) else x


def meta(cn):
    f, rows, t, _ = cn.execute("SELECT * FROM sys.meta")
    return {(s(r[0]), s(r[1])): s(r[2]) for r in rows}


bn.must(c, "CREATE TABLE t (id int64, k int64, w int64) BTREE", "CREATE")
for lo in range(1, 60001, 500):
    bn.must(c, "INSERT INTO t VALUES " + ",".join(f"({i},{i},{i})" for i in range(lo, lo + 500)), "INSERT")
t0 = time.time()
time.sleep(idle)
print(arm, "idle", idle)
while time.time() - t0 < idle + 14:
    m0 = meta(c)
    p = bn.sched_ns(srv.proc.pid)
    ts = time.time() - t0
    for q in range(100):
        c.execute("UPDATE t SET w = w WHERE w = -1")
    cpu = (bn.sched_ns(srv.proc.pid) - p) / 1000 / 100
    m1 = meta(c)
    L = int(m1[("contention", "contention_visibility_window_lookups")]) - int(m0[("contention", "contention_visibility_window_lookups")])
    print(f"  t+{ts:5.1f}s core {m0[('volume', 'core')] if ('volume', 'core') in m0 else '?'} cpu {cpu:7.1f} us  lookups/stmt {L / 100:8.0f}")
srv.stop()
