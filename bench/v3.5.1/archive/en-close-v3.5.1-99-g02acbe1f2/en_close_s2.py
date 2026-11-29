#!/usr/bin/env python3
"""EN-S4's scenario 2 (and 5) on EF-S1's drivers (tools/eqbench), OLD against NEW,
interleaved by round: one `matrix.py --engines kds --only <scn> --rounds 1` per
(round, arm), arm order alternating. Resumable (matrix.py skips a cell whose JSON
exists); progress in OUT/status for the watchdog."""
import os, subprocess, sys, time

out, work, tools, scn, rounds = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5])
bins = {"old": sys.argv[6], "new": sys.argv[7]}
os.makedirs(out, exist_ok=True)
open(os.path.join(out, "matrix.pid"), "w").write(str(os.getpid()))
for rnd in range(1, rounds + 1):
    arms = ["old", "new"] if rnd % 2 else ["new", "old"]
    for arm in arms:
        d = os.path.join(out, f"{arm}-r{rnd}")
        if os.path.exists(os.path.join(d, "timed.done")):
            continue
        open(os.path.join(out, "status"), "w").write(f"{time.strftime('%FT%TZ', time.gmtime())} {scn} round {rnd} {arm}\n")
        subprocess.run(["python3", os.path.join(tools, "matrix.py"), "--out", d, "--work", os.path.join(work, arm),
                        "--kds-bin", bins[arm], "--ora-home", "/nonexistent", "--ora-secret", "/nonexistent",
                        "--engines", "kds", "--only", scn, "--rounds", "1"] + sys.argv[8:], check=False)
open(os.path.join(out, "status"), "w").write(f"{time.strftime('%FT%TZ', time.gmtime())} ALL DONE\n")
open(os.path.join(out, "done"), "w").write("")
