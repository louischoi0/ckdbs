#!/usr/bin/env python3
"""GA-S3's close measurement (`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` §5):
the interleaved A/B of GA's whole change on GA-S0's cells.

    ga_s3.py --bin-a BASE --bin-b CLOSE --eqbench EQ --workdir DIR --port P --out RUNS.jsonl
             [--passes 5] [--width-passes 3] [--cells S5_1,S5_4,W16,W64,W256,SP] [--durs group,strict]

Two builds and no spike: arm `A` is the base build (the commit GA's code
opened over), arm `B` the close's. A pass runs every cell and durability on
both arms back to back, the order of the two arms alternating by pass, so no
arm always follows the other's page cache or thermal state. The cells are
GA-S0's (`ga_s0.py`): scenario 5 at one core and four, the width cells and
the spill cell. Beside S0's figures - the whole log's bytes, the rows, the
commit wait and its histogram, the roll-blocked tallies, the ASH samples of
the measured window - each run takes the server's CPU time over the window
(`/proc/<pid>/stat`, the server started by `exec` so the pid is its own) and,
for a counted cell, each statement's latency at the client. `SHOW META`'s
row tallies (`wal_row_*`, `wal_packed_row_*`) exist on arm B only.

The driver writes `<workdir>/heartbeat` after every run: a watchdog reads it.
"""
import argparse, json, os, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import ga_s0 as G  # noqa: E402

# The whole-page kinds and the row tallies, summed over the cores as the
# commits are (each is a core's own appends).
G.SUMMED = G.SUMMED + tuple(f"wal_{k}_{u}" for k in ("row", "packed_row", "image", "packed_image", "split",
                                                       "packed_split") for u in ("records", "bytes"))
TICK = os.sysconf("SC_CLK_TCK")
LAT = []  # one entry a `run_clients` call: the phase's client latency quantiles (us)


def cpu_s(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / TICK  # utime + stime


_snapshot, _delta = G.snapshot, G.delta


def snapshot(port, cores):
    s = _snapshot(port, cores)
    s["cpu"] = cpu_s(F.LIVE[-1].proc.pid)
    return s


def delta(a, b):
    d = _delta(a, b)
    d["cpu_s"], d["wall_s"] = b["cpu"] - a["cpu"], b["t"] - a["t"]
    return d


def run_clients(n_clients, per_client, connect, make):
    conns = [connect() for _ in range(n_clients)]
    bad = [0] * n_clients
    lat = [[] for _ in range(n_clients)]

    def run(tid):
        one = make(tid)
        for i in range(per_client):
            t = time.perf_counter()
            ok = one(conns[tid], i)
            lat[tid].append(time.perf_counter() - t)
            if not ok:
                bad[tid] += 1
    ths = [threading.Thread(target=run, args=(t,)) for t in range(n_clients)]
    t0 = time.time()
    for t in ths:
        t.start()
    for t in ths:
        t.join()
    took = time.time() - t0
    for c in conns:
        c.close()
    every = sorted(x for one in lat for x in one)
    LAT.append({f"p{int(q * 100)}": round(every[min(len(every) - 1, int(len(every) * q))] * 1e6)
                for q in (0, .25, .5, .75, .95, .99)} | {"max": round(every[-1] * 1e6)})
    return took, sum(bad)


G.snapshot, G.delta, G.run_clients = snapshot, delta, run_clients


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin-a", required=True)
    ap.add_argument("--bin-b", required=True)
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--passes", type=int, default=5)
    ap.add_argument("--width-passes", type=int, default=3)
    ap.add_argument("--cells", default="S5_1,S5_4,W16,W64,W256,SP")
    ap.add_argument("--durs", default="group,strict")
    a = ap.parse_args()
    a.bin_off = ""
    os.makedirs(a.workdir, exist_ok=True)
    bins = {"A": a.bin_a, "B": a.bin_b}
    beat = os.path.join(a.workdir, "heartbeat")
    try:
        with open(a.out, "a") as out:
            for p in range(a.passes):
                for cell in a.cells.split(","):
                    if not cell.startswith("S5") and p >= a.width_passes:
                        continue
                    for dur in a.durs.split(","):
                        for arm in (("A", "B") if p % 2 == 0 else ("B", "A")):
                            a.bin = bins[arm]
                            del LAT[:]
                            r = (G.s5_cell(a, int(cell[3:]), dur) if cell.startswith("S5")
                                 else G.width_cell(a, cell, dur))
                            r["arm"], r["pass"], r["t"] = arm, p, time.time()
                            for ph, lat in zip((r.get("phases") or {}).values(), LAT):
                                ph["client_us"] = lat
                            out.write(json.dumps(r, default=str) + "\n")
                            out.flush()
                            with open(beat, "w") as hb:
                                hb.write(f"{time.time():.0f} pass {p} {cell} {dur} {arm} done\n")
                            S.log(a.workdir, f"pass {p} {cell} {arm} {dur} done")
        with open(beat, "w") as hb:
            hb.write(f"{time.time():.0f} DONE\n")
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()


if __name__ == "__main__":
    main()
