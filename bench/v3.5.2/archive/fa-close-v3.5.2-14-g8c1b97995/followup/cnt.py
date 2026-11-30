import sys, os, time, json, argparse
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/tools")
import bn_census as bn, kwp
B = "/home/ukjin/bench-runs/fa/close/bin/kds_server."
arm, want = sys.argv[1], sys.argv[2]  # want: peer | zero
a = argparse.Namespace(workdir="/home/ukjin/bench-runs/fa/close/work", pin_server="1,2,3,5", cores=4,
                       durability="relaxed", reactor_cpus="1,2,3,5")
os.sched_setaffinity(0, {4})
srv = bn.Server(a, arm, B + arm, 17672, "cnt")
c = srv.conn


def s(x):
    return x.decode() if isinstance(x, bytes) else x


def meta(cn):
    f, rows, t, _ = cn.execute("SELECT * FROM sys.meta")
    return {f"{s(r[0])}.{s(r[1])}": s(r[2]) for r in rows}


def core(m):
    return int(m["volume.core"])


bn.must(c, "CREATE TABLE t (id int64, k int64, w int64) BTREE", "CREATE")
for lo in range(1, 60001, 500):
    bn.must(c, "INSERT INTO t VALUES " + ",".join(f"({i},{i},{i})" for i in range(lo, lo + 500)), "INSERT")
t0 = time.time()
# wait for the fast state
while True:
    m0 = meta(c)
    for q in range(50):
        c.execute("UPDATE t SET w = w WHERE w = -1")
    m1 = meta(c)
    d = int(m1["contention.contention_visibility_window_lookups"]) - int(m0["contention.contention_visibility_window_lookups"])
    if d == 0 and time.time() - t0 > 16:
        break
    if time.time() - t0 > 40:
        raise SystemExit("no fast state")
fast_at = time.time() - t0


def conn_on(pred, keep=()):
    for _ in range(100):
        cn = kwp.Connection("127.0.0.1", 17672, timeout=120)
        if pred(core(meta(cn))):
            return cn
        cn.close()
    raise SystemExit("no placement")


park = None
if arm == "B" and want == "peer":
    park = conn_on(lambda k: k == 0)
out = []
tries = 0
while len(out) < 3 and tries < 60:
    tries += 1
    cn = conn_on((lambda k: k >= 1) if want == "peer" else (lambda k: k == 0))
    m0 = meta(cn)
    p0 = meta(park) if park else None
    c0 = bn.sched_ns(srv.proc.pid)
    w0 = time.perf_counter()
    for q in range(200):
        cn.execute("UPDATE t SET w = w WHERE w = -1")
    wall = time.perf_counter() - w0
    cpu = bn.sched_ns(srv.proc.pid) - c0
    m1 = meta(cn)
    p1 = meta(park) if park else None
    if core(m0) != core(m1) or int(m1["contention.contention_visibility_window_lookups"]) != int(m0["contention.contention_visibility_window_lookups"]):
        cn.close()
        continue
    rec = {"core": core(m0), "wall_ms_per_stmt": wall * 1000 / 200, "cpu_us_per_stmt": cpu / 1000 / 200,
           "m0": m0, "m1": m1}
    if park and core(p0) == 0 and core(p1) == 0:
        rec["p0"], rec["p1"] = p0, p1
    out.append(rec)
    cn.close()
json.dump({"arm": arm, "want": want, "fast_at": fast_at, "runs": out}, open(f"/tmp/fa/cnt-{arm}-{want}.json", "w"))
print(arm, want, "fast_at", round(fast_at, 1), "loops", len(out), "tries", tries,
      [(r["core"], round(r["cpu_us_per_stmt"]), round(r["wall_ms_per_stmt"], 3)) for r in out])
srv.stop()
