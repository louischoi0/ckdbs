#!/usr/bin/env python3
"""WAL-AD-001-S1's cells (`instructions/v3.6.0/workorder-wal-ad-001-page-images-and-checkpoint-cadence.md`
§2 A2, A3, §6 S1): scenario 5 against `checkpoint_interval_ms`, each cell ended by a
`kill -9` and a timed mount on the same files.

    wal_ad_001_s1.py --bin BIN --eqbench EQ --probe PROBE --workdir DIR --port P --out RUNS.jsonl
                     [--cores 1,4] [--intervals 5000,30000,0,5000] [--seconds 60] [--rested 81480]

One build, unmodified (WAL-AD-001-R2). Per core count the intervals run in the
order given; the default order brackets the other intervals with an A/A pair at
5,000 ms. Scenario 5 as S0 ran it (eqbench `s5`, seed 5, alone=50, warmup=5,
terminals=8, `group`, 65,536 frames) with a `--seconds` mix. Method `DEV-GATED`
(WAL-AD-001-Q2 (a)): data file and log on the NVMe under `--workdir`; before each
cell 90 s idle and the lone-syncer probe at or above 90 % of `--rested`, re-probed
after 30 s more up to three times; the readings are kept in the cell. A gate
that never passes stops the driver (exit 4), its readings in the heartbeat.

Per cell: the mix window's delta (GA-S0's sums, the pool's image counters, the
checkpoint runs, ASH; the server's CPU from `/proc`), the WAL directory at the
kill, then the mount: its time to listen, core 0's `recovery_*` fields, and the
row census the closing check reads (WAL-AD-001-R6), before the kill and after
the mount. A census that differs (or a census read refused) stops the driver
(exit 3) and keeps the cell's files; a mount that does not listen stops it
through `dh_s0.Srv`'s "server did not listen" (exit 1), files kept.
"""
import argparse, json, os, shutil, signal, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import ga_s0 as G  # noqa: E402
import wal_ad_001_s0  # noqa: E402,F401 - patches G.snapshot with the pool's counters and checkpoint_runs

# The closing check's rows (`tools/eqbench/src/scenarios/s5_orderentry.rs`, the checks):
# every relation's count and the sums the checks compare.
CENSUS = [f"SELECT COUNT(*) FROM {t}" for t in (
    "s5_warehouses", "s5_districts", "s5_customers", "s5_items", "s5_stock", "s5_orders",
    "s5_order_lines", "s5_new_orders", "s5_history")] + [
    "SELECT SUM(o_ol_cnt) FROM s5_orders", "SELECT SUM(s_ytd) FROM s5_stock",
    "SELECT SUM(s_order_cnt) FROM s5_stock", "SELECT SUM(c_balance) FROM s5_customers",
    "SELECT SUM(h_amount) FROM s5_history", "SELECT SUM(w_ytd) FROM s5_warehouses",
    "SELECT SUM(d_next_o_id) FROM s5_districts"]


def census(conn):
    out = {}
    for q in CENSUS:
        try:
            _, rows, _, _ = conn.execute(q)
            out[q] = repr(rows[0][0]) if rows else None
        except Exception as e:  # noqa: BLE001 - a refused read is a census that differs
            out[q] = "error: " + str(e)
    return out


def cpu_s(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")


def dir_bytes(d):
    return sum(os.path.getsize(os.path.join(p, n)) for p, _, ns in os.walk(d) for n in ns)


def probe(a):
    """The lone syncer's syncs in 6 s, after `--rest` s idle; gate at 90 % of `--rested`."""
    tries = []
    for i in range(4):
        time.sleep(a.rest if i == 0 else 30)
        out = os.path.join(a.workdir, "probe.txt")
        # The probe appends: a run that wrote nothing would re-read the last cell's line.
        if os.path.exists(out):
            os.remove(out)
        subprocess.run([a.probe, out], check=True)
        line = open(out).read().splitlines()[-1]
        n = int(line.split("lone syncer: ")[1].split()[0])
        tries.append({"t": time.time(), "syncs": n, "line": line})
        if n >= 0.9 * a.rested:
            return {"passed": True, "tries": tries}
    return {"passed": False, "tries": tries}


def server(a, run, cores, interval, tag):
    data, conf = os.path.join(run, "run.db"), os.path.join(run, "run.conf")
    with open(conf, "w") as f:
        f.write(S.conf_text(data, a.port, cores, "group", 65536,
                            f"ash_interval_ms = 100\ncheckpoint_interval_ms = {interval}\n", run, tag))
    return S.Srv(a.bin, data, conf, {}, a.port, os.path.join(run, tag + ".stderr")), data


def cell(a, cores, interval, i):
    run = F.fresh(a, f"S5_{cores}-{interval}-{i}")
    F.port_free(a.port)
    srv, data = server(a, run, cores, interval, "run")
    F.LIVE.append(srv)
    status, out_json = os.path.join(run, "status"), os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "kds", "--kds", f"127.0.0.1:{a.port}", "--kds-durability", "group",
           "--scenario", "s5", "--seed", "5", "--set", f"seconds={a.seconds}", "--set", "alone=50",
           "--set", "warmup=5", "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
    load, bld = G.loadavg(), G.builders()
    p = subprocess.Popen(cmd, stdout=open(os.path.join(run, "eq.out"), "w"), stderr=subprocess.STDOUT)
    s0 = s1 = None
    c0 = c1 = None
    while p.poll() is None:
        try:
            st = open(status).read()
        except OSError:
            st = ""
        if s0 is None and "phase mix" in st:
            c0, s0 = cpu_s(srv.proc.pid), G.snapshot(a.port, cores)
        elif s0 is not None and s1 is None and "phase mix" not in st:
            c1, s1 = cpu_s(srv.proc.pid), G.snapshot(a.port, cores)
        time.sleep(0.05)
    if s0 is not None and s1 is None:
        c1, s1 = cpu_s(srv.proc.pid), G.snapshot(a.port, cores)
    try:
        eq = json.load(open(out_json))
    except (OSError, ValueError):
        eq = {}
    before = census(srv.conn)
    wal_dir = data + ".wal"
    wal_at_kill, files_at_kill = dir_bytes(wal_dir), sum(len(n) for _, _, n in os.walk(wal_dir))
    srv.conn.close()
    srv.proc.send_signal(signal.SIGKILL)
    srv.proc.wait()
    srv.err.close()
    F.LIVE.remove(srv)
    srv2, _ = server(a, run, cores, interval, "mount")
    F.LIVE.append(srv2)
    rec = {k: v for k, v in F.every_core(a.port, cores).get("0", {}).items() if k.startswith("recovery_")}
    after = census(srv2.conn)
    srv2.stop()
    F.LIVE.remove(srv2)
    mix = next((ph for ph in eq.get("phases", []) if ph.get("name") == "mix"), {})
    res = {"cell": f"S5_{cores}", "interval_ms": interval, "i": i, "eq_rc": p.returncode, "load": load,
           "builders": bld,
           "mix": {k: mix.get(k) for k in ("wall_s", "throughput_ops", "latency", "kinds", "rows", "errors")
                   if k in mix},
           "checks": eq.get("checks"), "d": G.delta(s0, s1) if s0 and s1 else None,
           "server_cpu_s": (c1 - c0) if c0 is not None and c1 is not None else None,
           "wal_dir_bytes_at_kill": wal_at_kill, "wal_files_at_kill": files_at_kill,
           "mount_s": srv2.mount_s, "recovery": rec, "census_before": before, "census_after": after,
           # A read refused (or empty) on both sides is equal and proves nothing.
           "census_equal": before == after and all(v is not None and not v.startswith("error: ")
                                                   for v in before.values())}
    if res["census_equal"]:
        shutil.rmtree(run, ignore_errors=True)  # a differing census keeps its files for the operator (R6)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--probe", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cores", default="1,4")
    ap.add_argument("--intervals", default="5000,30000,0,5000")
    ap.add_argument("--seconds", type=int, default=60)
    ap.add_argument("--rest", type=float, default=90)
    ap.add_argument("--rested", type=float, default=81480)
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    beat = os.path.join(a.workdir, "heartbeat")
    try:
        with open(a.out, "a") as out:
            for cores in (int(x) for x in a.cores.split(",")):
                for i, iv in enumerate(int(x) for x in a.intervals.split(",")):
                    with open(beat, "w") as hb:
                        hb.write(f"{time.time():.0f} S5_{cores} {iv} gate\n")
                    gate = probe(a)
                    if not gate["passed"]:  # DEV-GATED: a cell starts only on a passing probe
                        with open(beat, "w") as hb:
                            hb.write(f"{time.time():.0f} STOP gate failed S5_{cores} {iv} "
                                     f"{[t['syncs'] for t in gate['tries']]}\n")
                        sys.exit(4)
                    with open(beat, "w") as hb:
                        hb.write(f"{time.time():.0f} S5_{cores} {iv} run\n")
                    r = cell(a, cores, iv, i)
                    r["gate"], r["t"] = gate, time.time()
                    out.write(json.dumps(r, default=str) + "\n")
                    out.flush()
                    if not r["census_equal"]:
                        with open(beat, "w") as hb:
                            hb.write(f"{time.time():.0f} STOP census differs S5_{cores} {iv}\n")
                        sys.exit(3)
        with open(beat, "w") as hb:
            hb.write(f"{time.time():.0f} DONE\n")
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()
                srv.proc.wait()


if __name__ == "__main__":
    main()
