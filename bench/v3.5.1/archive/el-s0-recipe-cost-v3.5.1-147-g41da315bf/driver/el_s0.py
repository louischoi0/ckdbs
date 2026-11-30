#!/usr/bin/env python3
"""EL-S0 cost cell driver: one cell = fresh server, fresh data dir, one client.
usage: el_s0.py <cell> <round> <bin> <rundir> <n> <warm> <port>
cells: A (autocommit), R16 (recipe, char(16) token), R64 (recipe, int64 token),
RN (R64's statements pipelined in one write)."""
import os, sys, time, subprocess, json, signal
sys.path.insert(0, os.environ["KDS_TOOLS"])
import kwp
cell, rnd, binp, rundir, n, warm, port = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5]), int(sys.argv[6]), int(sys.argv[7])
d = os.path.join(rundir, "%s_r%s" % (cell, rnd)); os.makedirs(d + "/data", exist_ok=True)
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
    return tag
run("CREATE TABLE acct (id int64, bal int64)")
run("INSERT INTO acct VALUES (1, 0)")
run("CREATE TABLE tok16 (token char(16) PRIMARY KEY, state int64, result int64)")
run("CREATE TABLE tok64 (token int64 PRIMARY KEY, state int64, result int64)")
W = "UPDATE acct SET bal = bal + 10 WHERE id = 1"
ctr = [1000000]
def call_A():
    run(W)
def call_R16():
    ctr[0] += 1
    c.begin(); run("INSERT INTO tok16 VALUES ('T%015d', 1, 10)" % ctr[0]); run(W); c.commit()
def call_R64():
    ctr[0] += 1
    c.begin(); run("INSERT INTO tok64 VALUES (%d, 1, 10)" % ctr[0]); run(W); c.commit()
def call_RN():
    ctr[0] += 1
    out = kwp.frame(kwp.C_TXN_BEGIN, kwp._Writer().u8(0).take())
    for s in ("INSERT INTO tok64 VALUES (%d, 1, 10)" % ctr[0], W):
        out += kwp.frame(kwp.C_PARSE, kwp._Writer().s("").text(s).take()) + kwp._QUERY_TAIL
    out += kwp.frame(kwp.C_TXN_COMMIT)
    c.sock.sendall(out)
    txn_ok = 0; ready = 0
    while txn_ok < 2 or ready < 2:
        ft, fl, pl = c._recv_frame()
        if ft == kwp.S_TXN_OK: txn_ok += 1
        elif ft == kwp.S_READY: ready += 1
        elif ft == kwp.S_ERROR: raise RuntimeError("RN error %r" % pl)
fn = {"A": call_A, "R16": call_R16, "R64": call_R64, "RN": call_RN}[cell]
def cpu():
    f = open("/proc/%d/stat" % srv.pid).read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")
def waits():
    rows, tag, err = c.fetch("SELECT event, count, total_us FROM sys.wait_stats WHERE core IS NULL")
    if err: raise RuntimeError(err)
    return {r[0]: (int(r[1]), int(r[2])) for r in rows}
for _ in range(warm): fn()
w0 = waits(); c0 = cpu()
lat = []; pc = time.perf_counter
t0 = pc()
for _ in range(n):
    a = pc(); fn(); lat.append(pc() - a)
el = pc() - t0
c1 = cpu(); w1 = waits()
rows, tag, err = c.fetch("SELECT bal FROM acct WHERE id = 1")
bal = int(rows[0][0])
ss, _, _ = c.fetch("SELECT calls, cpu_us, shape_text FROM sys.statement_stats")
exp = 10 * (n + warm)
lat.sort()
def pct(p): return lat[min(len(lat) - 1, max(0, int(-(-p * len(lat) // 100)) - 1))] * 1e6
res = dict(cell=cell, round=int(rnd), n=n, warm=warm, elapsed_s=el, cps=n / el,
           p0=lat[0] * 1e6, p25=pct(25), p50=pct(50), p90=pct(90), p99=pct(99), max=lat[-1] * 1e6,
           mean=sum(lat) / n * 1e6, server_cpu_us_per_call=(c1 - c0) / n * 1e6,
           bal=bal, bal_expected=exp,
           waits_delta={k: [w1[k][0] - w0.get(k, (0, 0))[0], w1[k][1] - w0.get(k, (0, 0))[1]] for k in w1 if w1[k][0] - w0.get(k, (0, 0))[0]},
           statement_stats=[[r[0], r[1], r[2][:90]] for r in ss if "sys." not in r[2]])
json.dump(res, open(d + "/out.json", "w"), indent=1)
c.close(); srv.send_signal(signal.SIGTERM)
try: srv.wait(30)
except Exception: srv.kill()
print(cell, rnd, "cps=%.0f p50=%.0f p99=%.0f cpu/call=%.1f bal_ok=%s" % (res["cps"], res["p50"], res["p99"], res["server_cpu_us_per_call"], bal == exp), flush=True)
