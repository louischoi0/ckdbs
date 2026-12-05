#!/usr/bin/env python3
"""WAL-AE-001-S3's re-measure (the operator's word of 2026-12-04 on S3): GA-S3's
cells (`ga_s3.py`) run over any number of arms, the arm order rotated by pass.

    wal_ae_001_s3.py --arm A=BIN --arm A2=BIN --arm Acopy=BIN --arm B=BIN
                     --eqbench EQ --workdir DIR --port P --out RUNS.jsonl
                     [--passes 6] [--cells S5_4,W64] [--dur group]

Pass `p` runs the arms in the given order rotated left by `p`, so with four
arms every arm stands in every position once in four passes. One server is
alive at a time (each cell starts and stops its own).

Each run also records the host around it: `/proc/loadavg` (static under
PRoot, kept as read), and the CPU seconds every other visible process spent
in the 2 s before the run and over the run (`/proc/<pid>/stat`, utime + stime;
under PRoot only this namespace's processes are visible). A run whose wall
time is above twice the median of the same cell's earlier runs is re-run at
once on the same arm; both records are kept, the first marked `outlier`.

The driver writes `<workdir>/heartbeat` after every run: a watchdog reads it.
"""
import argparse, json, os, statistics, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ga_s3  # noqa: E402,F401  (installs its snapshot, delta and client latency into ga_s0)
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import ga_s0 as G  # noqa: E402

TICK = os.sysconf("SC_CLK_TCK")


def proc_cpu(skip):
    """Every visible process's utime + stime in seconds, by pid, `skip` left out."""
    out = {}
    for d in os.listdir("/proc"):
        if not d.isdigit() or int(d) in skip:
            continue
        try:
            f = open(f"/proc/{d}/stat").read().rsplit(")", 1)[1].split()
            out[int(d)] = (int(f[11]) + int(f[12])) / TICK
        except (OSError, IndexError, ValueError):
            pass
    return out


def others_s(a, b):
    """CPU seconds the processes alive in both snapshots spent between them."""
    return round(sum(max(0.0, b[p] - a[p]) for p in a.keys() & b.keys()), 2)


def one_run(a, cell, arm, binary):
    a.bin = binary
    del ga_s3.LAT[:]
    me = {os.getpid()}
    c0 = proc_cpu(me)
    time.sleep(2)
    c1 = proc_cpu(me)
    t0 = time.time()
    r = G.s5_cell(a, int(cell[3:]), a.dur) if cell.startswith("S5") else G.width_cell(a, cell, a.dur)
    took = time.time() - t0
    c2 = proc_cpu(me | {srv.proc.pid for srv in F.LIVE})
    for ph, lat in zip((r.get("phases") or {}).values(), ga_s3.LAT):
        ph["client_us"] = lat
    r.update(arm=arm, t=time.time(), run_s=round(took, 1), host={
        "loadavg": open("/proc/loadavg").read().split()[:3],
        "others_cpu_s_2s_before": others_s(c0, c1), "others_cpu_s_during": others_s(c1, c2)})
    return r


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arm", action="append", required=True, help="NAME=BINARY, in pass 0's order")
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--passes", type=int, default=6)
    ap.add_argument("--cells", default="S5_4,W64")
    ap.add_argument("--dur", default="group")
    a = ap.parse_args()
    a.bin_off = ""
    arms = [x.split("=", 1) for x in a.arm]
    os.makedirs(a.workdir, exist_ok=True)
    beat = os.path.join(a.workdir, "heartbeat")
    took = {}
    try:
        with open(a.out, "a") as out:
            for p in range(a.passes):
                order = arms[p % len(arms):] + arms[:p % len(arms)]
                for cell in a.cells.split(","):
                    for pos, (arm, binary) in enumerate(order):
                        for attempt in (0, 1):  # an outlier is re-run once; the re-run stands
                            r = one_run(a, cell, arm, binary)
                            r["pass"], r["pos"] = p, pos
                            prior = took.setdefault(cell, [])
                            slow = (attempt == 0 and len(prior) >= 2
                                    and r["run_s"] > 2 * statistics.median(prior))
                            r["outlier"] = slow
                            out.write(json.dumps(r, default=str) + "\n")
                            out.flush()
                            with open(beat, "w") as hb:
                                hb.write(f"{time.time():.0f} pass {p} {cell} {arm} {r['run_s']}s"
                                         f"{' outlier, re-run' if slow else ''}\n")
                            S.log(a.workdir, f"pass {p} {cell} {arm} pos {pos} {r['run_s']}s"
                                             f"{' OUTLIER' if slow else ''}")
                            if not slow:
                                prior.append(r["run_s"])
                                break
        with open(beat, "w") as hb:
            hb.write(f"{time.time():.0f} DONE\n")
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()


if __name__ == "__main__":
    main()
