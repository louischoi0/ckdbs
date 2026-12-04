#!/usr/bin/env python3
"""BTREE-AA-001-S0's measurement (`instructions/v3.6.0/workorder-btree-aa-001-split-logged-as-what-it-changed.md` §6).

    btree_aa_001_s0.py --bin BIN --eqbench EQ --workdir DIR --port P --out RUNS.jsonl
                       [--cells S5_1,S5_4,AI,RI] [--durs group]

One binary: the opening commit plus S0's spike (`include/kds/wal/baa_spike.hpp`
in `bench/<version>/archive/btree-aa-001-s0/spike.patch`), never landed. The
spike changes no record: beside each split record it counts the record by
shape (append, division, compaction, index), each page's packed bytes by
role, what B1 would have logged for an append split, and whether a held page
paid a write-fetch image after the newest CHECKPOINT_BEGIN (`baa_*` in SHOW
META, process-wide, read from one core; `baao_<oid>_*` by owning relation).

Cells (BTREE-AA-001-Q1 (a)): scenario 5 at one core and four (FY-S0's and
GA-S0's settings), and FY-S0's ascending (AI) and random (RI) insert cells.
Every run is its cell's only run, so each is its own last run and collects
its waits (`ash_interval_ms = 100`).
"""
import argparse, json, os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402

FRAMES = 65536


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
            if k in F.META or k.startswith("wal_kind"):
                total[k] = total.get(k, 0) + v
    one = metas.get("0") or next(iter(metas.values()))
    total.update({k: v for k, v in one.items() if k.startswith("baa")})  # process-wide
    total["wal_append_lsn"] = max(m.get("wal_append_lsn", 0) for m in metas.values())
    return {"t": time.time(), "meta": total,
            "waits": {r["event"]: {"count": int(r["count"]), "total_us": int(r["total_us"])} for r in ws},
            "flush_hist": {}, "ash_mark": max((int(r["sample_ts_us"]) for r in ash), default=0), "ash": ash}


F.snapshot = snapshot  # F.load_cell reads its module's `snapshot`


def relations(port):
    c = kwp.Connection("127.0.0.1", port, timeout=60)
    try:
        return {"tables": F.rows(c, "SELECT * FROM sys.tables"),
                "relation_stats": F.rows(c, "SELECT * FROM sys.relation_stats"),
                "indexes": F.rows(c, "SELECT * FROM sys.indexes")}
    finally:
        c.close()


def s5_cell(a, cores, dur):
    name = f"S5_{cores}"
    run = F.fresh(a, f"{name}-{dur}")
    srv = F.server(a, run, cores, dur, {}, frames=FRAMES)
    F.LIVE.append(srv)
    status, out_json = os.path.join(run, "status"), os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "kds", "--kds", f"127.0.0.1:{a.port}", "--kds-durability", dur,
           "--scenario", "s5", "--seed", "5", "--set", "seconds=20", "--set", "alone=50", "--set", "warmup=5",
           "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
    load = os.getloadavg()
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
    rel = relations(a.port)
    try:
        eq = json.load(open(out_json))
    except (OSError, ValueError):
        eq = {}
    srv.stop()
    mix = next((ph for ph in eq.get("phases", []) if ph.get("name") == "mix"), {})
    res = {"cell": name, "dur": dur, "cores": cores, "frames": FRAMES, "eq_rc": p.returncode, "load": load,
           "mix": {k: mix.get(k) for k in ("ops", "wall_s", "ops_per_s", "counts", "errors") if k in mix},
           "checks": eq.get("checks"), "d": F.delta(s0, s1) if s0 and s1 else None, "end": end, "rel": rel}
    shutil.rmtree(run, ignore_errors=True)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--bin-off", default="")  # fy_s0.server reads it
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cells", default="S5_1,S5_4,AI,RI")
    ap.add_argument("--durs", default="group")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    with open(a.out, "a") as out:
        for cell in a.cells.split(","):
            for dur in a.durs.split(","):
                if cell.startswith("S5_"):
                    r = s5_cell(a, int(cell[3:]), dur)
                else:
                    r = F.load_cell(a, cell, "pack", dur)  # FY-S0's cell, no spike switch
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
