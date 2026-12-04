#!/usr/bin/env python3
"""WAL-AE-001-S0's measurement (`instructions/v3.6.0/workorder-wal-ae-001-update-as-one-record.md` §6).

    wal_ae_001_s0.py --bin BIN --eqbench EQ --workdir DIR --port P --out RUNS.jsonl
                     [--cells S5_1,S5_4,S5_1q,S5_4q,W16,W64,W256,SP] [--durs group]

One binary: the opening commit plus S0's spike (`include/kds/wal/ae_spike.hpp`
in `bench/v3.6.5/archive/wal-ae-001-s0/spike.patch`), never landed. The spike changes no record;
beside today's two records of an UPDATE (E0) it counts what E1 and E2 would
have appended, packed, and at every writeback copy whether E2a's order held
(`ae_*` in SHOW META, process-wide, read from one core).

Cells (WAL-AE-001-Q1 (a)): GA-S0's - scenario 5 at one core and four (S5_1,
S5_4) and the width and spill cells W16, W64, W256, SP (`tools/ga_s0.py`) -
and scenario 5 at a quarter of the bench's pool (S5_1q, S5_4q: 16,384 frames
against 65,536), so that writeback order is exercised. Every run is its
cell's only run, so each is its own last run and collects its waits
(`ash_interval_ms = 100`).
"""
import argparse, json, os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import ga_s0 as G  # noqa: E402

FRAMES, QUARTER = 65536, 16384


def snapshot(port, cores):
    metas = F.every_core(port, cores)
    c = kwp.Connection("127.0.0.1", port, timeout=60)
    try:
        ws = [r for r in F.rows(c, "SELECT * FROM sys.wait_stats") if r.get("core") == "NULL"]
        ash = F.rows(c, "SELECT sample_ts_us, core, state, event, class FROM sys.ash")
    finally:
        c.close()
    total = {}
    for m in metas.values():
        for k, v in m.items():
            if k in G.SUMMED or k.startswith("wal_kind") or k.startswith("wal_packed_row") \
                    or k.startswith("wal_row"):
                total[k] = total.get(k, 0) + v
    one = metas.get("0") or next(iter(metas.values()))
    total.update({k: v for k, v in one.items() if k.startswith("ae_") or "roll" in k})  # process-wide, as GA reads them
    total["wal_append_lsn"] = max(m.get("wal_append_lsn", 0) for m in metas.values())
    return {"t": time.time(), "meta": total,
            "waits": {r["event"]: {"count": int(r["count"]), "total_us": int(r["total_us"])} for r in ws},
            "flush_hist": {}, "ash_mark": max((int(r["sample_ts_us"]) for r in ash), default=0), "ash": ash}


def width_cell(a, cell, dur):
    run = F.fresh(a, f"{cell}-{dur}")
    srv = F.server(a, run, 1, dur, {}, frames=FRAMES)
    F.LIVE.append(srv)
    srv.conn.query(f"CREATE TABLE w (id int64, k int64, n int64, s varchar({G.width_of(cell)})) BTREE")
    res = {"cell": cell, "dur": dur, "frames": FRAMES, "phases": {}, "load": G.loadavg(),
           "builders": "n/a (no pgrep on the host; the run holds mlock measure)"}
    for name, per, maker, tag in G.width_phases(cell):
        s0 = snapshot(a.port, 1)

        def make(tid, maker=maker, tag=tag):
            stmt = maker(tid)
            return lambda c, i: c.query(stmt(i))[0].startswith(tag)
        took, bad = G.run_clients(G.CLIENTS, per, lambda: kwp.Connection("127.0.0.1", a.port, timeout=300), make)
        s1 = snapshot(a.port, 1)
        res["phases"][name] = {"rows": per * G.CLIENTS - bad, "bad": bad, "window_s": took, "d": G.delta(s0, s1)}
    # The end state: the counters whole, the run's open owed updates and waits.
    res["end"] = snapshot(a.port, 1)["meta"]
    srv.stop()
    shutil.rmtree(run, ignore_errors=True)
    return res


def s5_cell(a, cores, dur, frames, name):
    run = F.fresh(a, f"{name}-{dur}")
    srv = F.server(a, run, cores, dur, {}, frames=frames)
    F.LIVE.append(srv)
    status, out_json = os.path.join(run, "status"), os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "kds", "--kds", f"127.0.0.1:{a.port}", "--kds-durability", dur,
           "--scenario", "s5", "--seed", "5", "--set", "seconds=20", "--set", "alone=50", "--set", "warmup=5",
           "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
    load, bld = G.loadavg(), "n/a (no pgrep on the host; the run holds mlock measure)"
    p = subprocess.Popen(cmd, stdout=open(os.path.join(run, "eq.out"), "w"), stderr=subprocess.STDOUT)
    s0 = s1 = None
    while p.poll() is None:
        try:
            st = open(status).read()
        except OSError:
            st = ""
        if s0 is None and "phase mix" in st:
            s0 = snapshot(a.port, cores)
        elif s0 is not None and s1 is None and "phase mix" not in st:
            s1 = snapshot(a.port, cores)
        time.sleep(0.05)
    if s0 is not None and s1 is None:
        s1 = snapshot(a.port, cores)
    end = snapshot(a.port, cores)["meta"]
    try:
        eq = json.load(open(out_json))
    except (OSError, ValueError):
        eq = {}
    srv.stop()
    mix = next((ph for ph in eq.get("phases", []) if ph.get("name") == "mix"), {})
    res = {"cell": name, "dur": dur, "cores": cores, "frames": frames, "eq_rc": p.returncode,
           "load": load, "builders": bld,
           "mix": {k: mix.get(k) for k in ("wall_s", "throughput_ops", "rows", "errors") if k in mix},
           "checks": eq.get("checks"), "d": G.delta(s0, s1) if s0 and s1 else None, "end": end}
    shutil.rmtree(run, ignore_errors=True)
    return res


S5 = {"S5_1": (1, FRAMES), "S5_4": (4, FRAMES), "S5_1q": (1, QUARTER), "S5_4q": (4, QUARTER)}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--bin-off", default="")  # fy_s0.server reads it
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cells", default="S5_1,S5_4,S5_1q,S5_4q,W16,W64,W256,SP")
    ap.add_argument("--durs", default="group")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    with open(a.out, "a") as out:
        for cell in a.cells.split(","):
            for dur in a.durs.split(","):
                r = s5_cell(a, S5[cell][0], dur, S5[cell][1], cell) if cell in S5 else width_cell(a, cell, dur)
                r["t"] = time.time()
                out.write(json.dumps(r, default=str) + "\n")
                out.flush()
                S.log(a.workdir, f"{cell} {dur} done")
    S.log(a.workdir, "ALL DONE")


if __name__ == "__main__":
    try:
        main()
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()
