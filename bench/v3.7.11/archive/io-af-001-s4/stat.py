#!/usr/bin/env python3
"""Instructions, cycles and misses an operation, server binaries side by side on C02 (4 cores):
stat.py OUT ROUNDS name=binary[:conf-line] ..."""
import json, os, subprocess, sys, statistics as st, types
H = os.path.expanduser("~/bench-runs/io-af-001/s4")
sys.path.insert(0, "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-af-001/tools")
import dk_close, key_ab_001_close as ka, plan_ae_002_s1 as s1
EV = "instructions:u,instructions:k,cycles:u,cycles:k,L1-icache-load-misses:u,iTLB-load-misses:u,branch-misses:u,L1-dcache-load-misses:u"
out, rounds, arms = sys.argv[1], int(sys.argv[2]), [a.split("=", 1) for a in sys.argv[3:]]
rows = []
for r in range(rounds):
    for name, spec in arms[r % len(arms):] + arms[:r % len(arms)]:
        b, _, conf = spec.partition(":")
        a = types.SimpleNamespace(a=f"{H}/{b}", b=f"{H}/{b}", workdir=f"{H}/work")
        with ka.server(a, "A", f"{H}/work/w1-A", 4, 262144, s1.C02 + (conf + "\n" if conf else "")) as s:
            p = subprocess.Popen(["perf", "stat", "-x,", "-e", EV, "-p", str(s.proc.pid), "-o", f"{H}/work/stat.txt", "--delay", "3000", "--timeout", "8000"], stderr=subprocess.DEVNULL)
            subprocess.run(["taskset", "-c", "4-7", os.path.expanduser("~/bench-runs/vheap-aa-001/s6/oltpc"), "run", "--engine", "kds", "--conn", f"127.0.0.1:{s1.PORT}",
                            "--warehouses", "1", "--terminals", "16", "--rampup", "2", "--measure", "10", "--seed", str(r + 1), "--templates", "mixed", "--out", f"{H}/work/run.json"], check=True, stdout=subprocess.DEVNULL)
            p.wait()
        tps = json.load(open(f"{H}/work/run.json"))["throughput"]["tpm"] / 60
        row = {"arm": name, "tps": tps}
        for line in open(f"{H}/work/stat.txt"):
            f = line.split(",")
            if len(f) > 3 and f[0].replace(".", "").isdigit():
                row[f[2]] = row.get(f[2], 0) + float(f[0]) / (tps * 8)
        rows.append(row)
        json.dump(rows, open(f"{H}/{out}.json", "w"))
for k in rows[0]:
    if k != "arm":
        print(f"{k:45}" + "  ".join(f"{n} {st.median(r[k] for r in rows if r['arm'] == n):,.1f}" for n, _ in arms))
