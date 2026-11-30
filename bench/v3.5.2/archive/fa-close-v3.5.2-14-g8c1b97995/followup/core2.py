import sys, os, time, json, argparse
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/fa-what-still-stops-a-core/tools")
import bn_census as bn, kwp
B = "/home/ukjin/bench-runs/fa/close/bin/kds_server."
arm = sys.argv[1]
out = {}
a = argparse.Namespace(workdir="/home/ukjin/bench-runs/fa/close/work", pin_server="1,2,3,5", cores=4,
                       durability="relaxed", reactor_cpus="1,2,3,5")
os.sched_setaffinity(0, {4})
srv = bn.Server(a, arm, B + arm, 17670, "core")
c = srv.conn


def s(x):
    return x.decode() if isinstance(x, bytes) else x


def meta(cn):
    f, rows, t, _ = cn.execute("SELECT * FROM sys.meta")
    return {(s(r[0]), s(r[1])): s(r[2]) for r in rows}


out["fresh"] = {f"{k[0]}.{k[1]}": v for k, v in meta(c).items()}
bn.must(c, "CREATE TABLE t (id int64, k int64, w int64) BTREE", "CREATE")
for lo in range(1, 60001, 500):
    bn.must(c, "INSERT INTO t VALUES " + ",".join(f"({i},{i},{i})" for i in range(lo, lo + 500)), "INSERT")
time.sleep(1)
out["loaded"] = {f"{k[0]}.{k[1]}": v for k, v in meta(c).items()}


def core_of(m):
    for k, v in m.items():
        if k[1] == "core":
            return int(v)
    return None


res = []
nxt = [1000000]
want = {("walkupd", 0): 0, ("walkupd", 1): 0}
tries = 0
while min(want.values()) < 3 and tries < 40:
    tries += 1
    cn = c if tries == 1 else kwp.Connection("127.0.0.1", 17670, timeout=120)
    cn.prepare("ins", "INSERT INTO t VALUES (?, ?, ?)")
    m0 = meta(cn)
    k0 = core_of(m0)
    for shape in ("walkupd",):
        key = (shape, 0 if k0 == 0 else 1)
        if want[key] >= 3:
            continue
        n = 300 if shape == "walkupd" else 10000
        mm0 = meta(cn)
        c0 = bn.sched_ns(srv.proc.pid)
        w0 = time.perf_counter()
        for q in range(n):
            if shape == "walkupd":
                cn.execute("UPDATE t SET w = w WHERE w = -1")
            else:
                cn.execute_prepared("ins", [kwp.Connection.int64(nxt[0]), kwp.Connection.int64(1), kwp.Connection.int64(1)])
                nxt[0] += 1
        w = time.perf_counter() - w0
        cpu = bn.sched_ns(srv.proc.pid) - c0
        mm1 = meta(cn)
        k1 = core_of(mm1)
        dl = {}
        for k in mm1:
            if ("window" in k[1] or "carve" in k[1]) and "longest" not in k[1]:
                try:
                    dl[k[1]] = int(mm1[k]) - int(mm0.get(k) or 0)
                except (TypeError, ValueError):
                    pass
        res.append({"shape": shape, "core_before": k0, "core_after": k1, "cpu_us": cpu / 1000 / n, "stmts_s": n / w, "d": dl})
        if k1 == k0 and not (shape == "walkupd" and k0 is None):
            want[key] += 1
    if cn is not c:
        cn.close()
out["res"] = res
out["after"] = {f"{k[0]}.{k[1]}": v for k, v in meta(c).items()}
out["tries"] = tries
json.dump(out, open(f"/tmp/fa/core2-{arm}.json", "w"), indent=1)
srv.stop()
