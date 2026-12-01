#!/usr/bin/env python3
"""Server instructions per keyed update, per binary: (I(N updates) - I(0 updates)) / N."""
import os, shutil, subprocess, sys, time
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fr/tools")
from ckdbs_cli import ServerConnection
W = "/home/ukjin/bench-runs/wf-fr"
ROWS, N = 20000, 20000

def run(binpath, tag, updates, port):
    d = f"{W}/instr/{tag}"
    shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
    conf = f"{d}/s.conf"
    open(conf, "w").write(f"data_file = {d}/d.db\nport = {port}\ncores = 1\ndurability = relaxed\n"
                          f"buffer_pool_frames = 65536\nlog_file = s.log\nlog_dir = {d}\nlog_level = warn\n")
    out = f"{d}/perf.csv"
    proc = subprocess.Popen(["perf", "stat", "-e", "instructions:u", "-x", ",", "-o", out, "--",
                             "taskset", "-c", "0-7", binpath, "--config", conf],
                            stdout=open(f"{d}/s.stderr", "w"), stderr=subprocess.STDOUT)
    deadline = time.time() + 60
    while True:
        try:
            c = ServerConnection("127.0.0.1", port, timeout=120); break
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                raise SystemExit("server did not listen: " + open(f"{d}/s.stderr").read()[:400])
            time.sleep(0.1)
    c.send_command("CREATE TABLE t (id int64, v int64) BTREE")
    for lo in range(1, ROWS + 1, 500):
        c.send_command("INSERT INTO t VALUES " + ", ".join(f"({k}, 0)" for k in range(lo, lo + 500)))
    for i in range(updates):
        c.send_command(f"UPDATE t SET v = v + 1 WHERE id = {1 + (i * 7919) % ROWS}")
    try:
        c.send_command("STOP")
    except Exception:
        pass
    proc.wait(60)
    for line in open(out):
        parts = line.split(",")
        if len(parts) > 2 and "instructions" in parts[2] and parts[0].isdigit():
            return int(parts[0])
    raise SystemExit("no count in " + out + ": " + open(out).read()[:300])

bins = {"base": f"{W}/base-build/kds_server",
        "head": "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fr/build-release/kds_server"}
res = {}
for rnd in range(3):
    for name, path in bins.items():
        i0 = run(path, f"{name}0", 0, 15991)
        iN = run(path, f"{name}N", N, 15991)
        res.setdefault(name, []).append((iN - i0) / N)
        print(rnd, name, f"I0={i0} IN={iN} per_update={(iN - i0) / N:.1f}", flush=True)
for name, v in res.items():
    print(name, "instructions per keyed update:", [round(x, 1) for x in v])
