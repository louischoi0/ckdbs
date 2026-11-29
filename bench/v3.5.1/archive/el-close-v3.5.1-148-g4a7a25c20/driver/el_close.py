#!/usr/bin/env python3
"""EL close overhead cell: one cell = fresh server, fresh data dir, one KWP client.
usage: el_close.py <cell S|U|I|D> <size> <arm> <round> <bin> <rundir> <n> <warm> <port>
Table t (id int64 PRIMARY KEY, v int64), BTREE by default (single int64 PK = Keystone).
S: SELECT v FROM t WHERE id = k      (size rows, keys a seeded shuffle cycled)
U: UPDATE t SET v = v + 1 WHERE id = k (size rows)
I: INSERT INTO t VALUES (k, 1)        (size rows preloaded, then warm+n new ids)
D: DELETE FROM t WHERE id = k         (size is ignored: warm+n+1000 rows preloaded, warm+n deleted)
"""
import os, sys, time, subprocess, json, signal, random
sys.path.insert(0, os.environ["KDS_TOOLS"])
import kwp
cell, size, arm, rnd, binp, rundir, n, warm, port = (sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4],
    sys.argv[5], sys.argv[6], int(sys.argv[7]), int(sys.argv[8]), int(sys.argv[9]))
name = "%s%d_%s_r%s" % (cell, size, arm, rnd)
d = os.path.join(rundir, name); os.makedirs(d + "/data", exist_ok=True)
conf = d + "/kds.conf"
open(conf, "w").write("data_file = %s/data/kds.db\ncores = 1\nport = %d\ndurability = group\nlog_dir = %s/data\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 262144\n" % (d, port, d))
srv = subprocess.Popen(["taskset", "-c", "0-7", binp, "--config", conf], stdout=open(d + "/stdout", "w"), stderr=open(d + "/stderr", "w"))
c = None
for _ in range(200):
    try:
        c = kwp.Connection("127.0.0.1", port); break
    except OSError: time.sleep(0.1)
subprocess.run(["taskset", "-cp", "10-11", str(os.getpid())], capture_output=True)
def run(sql):
    tag, rows, pb, err = c.query(sql)
    if err: raise RuntimeError("%s -> %s" % (sql, err))
    return rows
def load(lo, hi):
    for a in range(lo, hi, 500):
        b = min(hi, a + 500)
        run("INSERT INTO t VALUES " + ",".join("(%d, 1)" % i for i in range(a, b)))
run("CREATE TABLE t (id int64 PRIMARY KEY, v int64)")
total = warm + n
rng = random.Random(1)
if cell == "D":
    nrows = total + 1000
    load(1, nrows + 1)
    keys = list(range(1, nrows + 1)); rng.shuffle(keys); keys = keys[:total]
else:
    nrows = size
    load(1, nrows + 1)
    keys = [rng.randint(1, nrows) for _ in range(total)]
idx = [0]
def nxt():
    k = keys[idx[0]]; idx[0] += 1; return k
nxt_ins = [nrows]
def call():
    if cell == "S":
        r = run("SELECT v FROM t WHERE id = %d" % nxt())
        if r != 1: raise RuntimeError("select rows %r" % (r,))
    elif cell == "U":
        run("UPDATE t SET v = v + 1 WHERE id = %d" % nxt())
    elif cell == "I":
        nxt_ins[0] += 1; run("INSERT INTO t VALUES (%d, 1)" % nxt_ins[0])
    else:
        run("DELETE FROM t WHERE id = %d" % nxt())
def cpu():
    f = open("/proc/%d/stat" % srv.pid).read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")
def waits():
    rows, tag, err = c.fetch("SELECT event, count, total_us FROM sys.wait_stats WHERE core IS NULL")
    if err: raise RuntimeError(err)
    return {r[0]: (int(r[1]), int(r[2])) for r in rows}
def stmts():
    rows, tag, err = c.fetch("SELECT calls, cpu_us, shape_text FROM sys.statement_stats")
    if err: raise RuntimeError(err)
    out = {}
    for r in rows:
        if "sys." in r[2]: continue
        k = r[2].split()[0].upper()
        a = out.setdefault(k, [0, 0]); a[0] += int(r[0]); a[1] += int(r[1])
    return out
for _ in range(warm): call()
w0 = waits(); s0 = stmts(); c0 = cpu()
lat = []; pc = time.perf_counter
t0 = pc()
for _ in range(n):
    a = pc(); call(); lat.append(pc() - a)
el = pc() - t0
c1 = cpu(); w1 = waits(); s1 = stmts()
rows, tag, err = c.fetch("SELECT COUNT(*), SUM(v) FROM t")
cnt, sm = int(rows[0][0]), int(rows[0][1]) if rows[0][1] is not None else 0
if cell == "S": ok = cnt == nrows
elif cell == "U": ok = cnt == nrows and sm == nrows + total
elif cell == "I": ok = cnt == nrows + total and sm == cnt
else: ok = cnt == nrows - total and sm == cnt
lat.sort()
def pct(p): return lat[min(len(lat) - 1, max(0, int(-(-p * len(lat) // 100)) - 1))] * 1e6
kind = {"S": "SELECT", "U": "UPDATE", "I": "INSERT", "D": "DELETE"}[cell]
dc = s1.get(kind, [0, 0])[0] - s0.get(kind, [0, 0])[0]
du = s1.get(kind, [0, 0])[1] - s0.get(kind, [0, 0])[1]
res = dict(cell=cell, size=size, arm=arm, round=int(rnd), n=n, warm=warm, elapsed_s=el, qps=n / el,
           p0=lat[0] * 1e6, p25=pct(25), p50=pct(50), p90=pct(90), p99=pct(99), max=lat[-1] * 1e6,
           mean=sum(lat) / n * 1e6, proc_cpu_us_per_call=(c1 - c0) / n * 1e6,
           stmt_calls=dc, stmt_cpu_us_per_call=(du / dc if dc else None),
           count=cnt, sum_v=sm, nrows=nrows, check_ok=ok,
           waits_delta={k: [w1[k][0] - w0.get(k, (0, 0))[0], w1[k][1] - w0.get(k, (0, 0))[1]] for k in w1 if w1[k][0] - w0.get(k, (0, 0))[0]})
json.dump(res, open(d + "/out.json", "w"), indent=1)
c.close(); srv.send_signal(signal.SIGTERM)
try: srv.wait(30)
except Exception: srv.kill()
subprocess.run(["rm", "-rf", d + "/data"])
print(name, "qps=%.0f p50=%.0f p99=%.0f stmtcpu=%.3f proc=%.2f ok=%s" % (res["qps"], res["p50"], res["p99"], res["stmt_cpu_us_per_call"] or -1, res["proc_cpu_us_per_call"], ok), flush=True)
