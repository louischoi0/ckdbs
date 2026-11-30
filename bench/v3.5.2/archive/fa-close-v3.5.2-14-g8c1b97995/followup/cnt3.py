import sys, os, time, json, argparse
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/tools")
import bn_census as bn, kwp
B = "/home/ukjin/bench-runs/fa/close/bin/kds_server."
arm = sys.argv[1]
prio = len(sys.argv) > 2
a = argparse.Namespace(workdir="/home/ukjin/bench-runs/fa/close/work", pin_server="1,2,3,5", cores=4,
                       durability="relaxed", reactor_cpus="1,2,3,5")
os.sched_setaffinity(0, {4})
srv = bn.Server(a, arm, B + arm, 17673, "c7")
c = srv.conn


def s(x):
    return x.decode() if isinstance(x, bytes) else x


def meta(cn):
    f, rows, t, _ = cn.execute("SELECT * FROM sys.meta")
    return {f"{s(r[0])}.{s(r[1])}": s(r[2]) for r in rows}


def core(m):
    return int(m["volume.core"])


LK = "contention.contention_visibility_window_lookups"
POLL = "sched.sched_foreground_polls"
bn.must(c, "CREATE TABLE t (id int64, k int64, w int64) BTREE", "CREATE")
for lo in range(1, 60001, 500):
    bn.must(c, "INSERT INTO t VALUES " + ",".join(f"({i},{i},{i})" for i in range(lo, lo + 500)), "INSERT")
t0 = time.time()
while True:
    m0 = meta(c)
    for q in range(50):
        c.execute("UPDATE t SET w = w WHERE w = -1")
    m1 = meta(c)
    if int(m1[LK]) == int(m0[LK]) and time.time() - t0 > 16:
        break
    if time.time() - t0 > 40:
        raise SystemExit("no fast state")


def conn_on(pred, analytic=False):
    for _ in range(100):
        cn = kwp.Connection("127.0.0.1", 17673, timeout=120)
        if analytic:
            cn.execute("SET PRIORITY analytic")
        if pred(core(meta(cn))):
            return cn
        cn.close()
    return None


def loops(label, pred, analytic=False, n=2):
    res = []
    tries = 0
    while len(res) < n and tries < 40:
        tries += 1
        cn = conn_on(pred, analytic)
        if cn is None:
            break
        m0 = meta(cn)
        c0 = bn.sched_ns(srv.proc.pid)
        for q in range(200):
            cn.execute("UPDATE t SET w = w WHERE w = -1")
        cpu = bn.sched_ns(srv.proc.pid) - c0
        m1 = meta(cn)
        cn.close()
        if core(m0) != core(m1) or int(m1[LK]) != int(m0[LK]):
            continue
        res.append((core(m0), round(cpu / 1000 / 200), round((float(m1[POLL]) - float(m0[POLL])) / 200, 2),
                    round((float(m1["sched.sched_foreground_polled_us"]) - float(m0["sched.sched_foreground_polled_us"])) / 200), round((float(m1["pool.pool_hits"]) - float(m0["pool.pool_hits"])) / 200)))
    print(arm, label, "(core, cpu us/stmt, polls/stmt, polled us/stmt):", res, "tries", tries, flush=True)


loops("peer", lambda k: k >= 1)
loops("core0", lambda k: k == 0)
if prio:
    loops("analytic, wanting a peer", lambda k: k >= 1, analytic=True, n=2)
    loops("analytic, any core", lambda k: True, analytic=True, n=2)
    loops("peer again", lambda k: k >= 1)
srv.stop()
