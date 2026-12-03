#!/usr/bin/env python3
"""GA-S0's measurement (`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` §5).

    ga_s0.py --bin BIN --eqbench EQ --workdir DIR --port P --out RUNS.jsonl
             [--cells S5_1,S5_4,W16,W64,W256,SP] [--durs group,strict] [--pg-port N]

One binary: the measured commit plus GA-S0's spike, never landed. The spike
changes no record: it counts, for every row record the engine appends, the
bytes by part (the envelope, a tagged cell's padding, the other zero bytes,
the carried cells, the assigned bytes) and what each candidate would have
appended in its place - the payload packed by 8-byte words (V1), the same by
a run-length form (GA-Q4 (b)), an update's redo as its assigned cells (V2) -
with the time each took. So one run a cell and durability carries the engine
as it is and every candidate.

Cells: S5_1 and S5_4 eqbench's scenario 5 mix at one core and four (FY-S0's
settings); W16, W64 and W256 one table `(id, k, n, s varchar(N))` holding a
12-byte value, 20,000 inserts then 20,000 single-counter updates by 4 clients
(GA-Q5); SP the same table at varchar(16) with a 200-byte value, which
spills: 10,000 inserts, 10,000 counter updates, 10,000 updates of the spilled
value. Each takes the whole log's bytes (`wal_append_lsn`'s delta), the rows
written, the commit wait (`commit.wal_flush`'s count, time and log2
histogram), the roll-blocked tallies, every record kind's bytes and the
spike's `ga_*` counters. `--pg-port` runs the same cells on a PostgreSQL 18
container at its defaults (`tools/eqbench/servers.sh pg-up`), reading the
log's bytes from `pg_stat_wal` and its split from `pg_waldump --stats`.
Every run is its cell's only run, so each is its own last run and collects
its waits (`ash_interval_ms = 100`, bench/README.md).
"""
import argparse, json, os, random, shutil, string, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dh_s0 as S  # noqa: E402
import fy_s0 as F  # noqa: E402
import pg_wire  # noqa: E402

HERE = os.path.dirname(os.path.abspath(__file__))
SUMMED = ("commits", "wal_roll_blocked_waits", "wal_roll_blocked_wait_us", "wal_syncs", "wal_sync_calls")


def loadavg():
    return open("/proc/loadavg").read().split()[:3]


def builders():
    r = subprocess.run(["pgrep", "-a", "-f", "cc1plus|cmake --build|ctest"], capture_output=True, text=True)
    return len([x for x in r.stdout.splitlines() if "pgrep" not in x])


def snapshot(port, cores):
    metas = F.every_core(port, cores)
    c = kwp.Connection("127.0.0.1", port, timeout=60)
    try:
        ws = [r for r in F.rows(c, "SELECT * FROM sys.wait_stats") if r.get("core") == "NULL"]
        hist = {}
        for r in F.rows(c, "SELECT * FROM sys.wait_histogram"):
            if r["event"] == "commit.wal_flush":
                hist[r["bucket"]] = hist.get(r["bucket"], 0) + int(r["count"])
        ash = F.rows(c, "SELECT sample_ts_us, core, state, event, class FROM sys.ash")
    finally:
        c.close()
    total = {}
    for m in metas.values():
        for k, v in m.items():
            if k in SUMMED or k.startswith("wal_kind"):
                total[k] = total.get(k, 0) + v
    one = metas.get("0") or next(iter(metas.values()))
    # The spike's counters are the process's, the same on every core; so are
    # the stream's roll tallies and the append LSN.
    total.update({k: v for k, v in one.items() if k.startswith("ga_") or "roll" in k})
    total["wal_append_lsn"] = max(m.get("wal_append_lsn", 0) for m in metas.values())
    return {"t": time.time(), "meta": total,
            "waits": {r["event"]: {"count": int(r["count"]), "total_us": int(r["total_us"])} for r in ws},
            "flush_hist": hist, "ash_mark": max((int(r["sample_ts_us"]) for r in ash), default=0), "ash": ash}


def ash_summary(rows):
    out = {}
    for r in rows:
        k = f"{r['core']}|{r['state']}|{r['event']}|{r['class']}"
        out[k] = out.get(k, 0) + 1
    return out


def delta(a, b):
    d = F.delta(a, b)
    d["ash"] = ash_summary(d["ash"])
    return d


def run_clients(n_clients, per_client, connect, make):
    """`per_client` statements on each of `n_clients` connections; answers (seconds, errors)."""
    conns = [connect() for _ in range(n_clients)]
    bad = [0] * n_clients

    def run(tid):
        one = make(tid)
        for i in range(per_client):
            if not one(conns[tid], i):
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
    return took, sum(bad)


ALPHA = string.ascii_letters + string.digits
CLIENTS = 4


def width_phases(cell):
    """The phases of a width cell or the spill cell: (name, per-client count, statement maker)."""
    spill = cell == "SP"
    n = 10000 if spill else 20000
    per = n // CLIENTS
    vlen = 200 if spill else 12

    def val(rnd):
        return "".join(rnd.choice(ALPHA) for _ in range(vlen))

    def ins(tid):
        rnd = random.Random(100 + tid)
        return lambda i: f"INSERT INTO w VALUES ({tid * per + i + 1}, {rnd.randint(1, 10**6)}, 0, '{val(rnd)}')"

    def upd(tid):
        return lambda i: f"UPDATE w SET n = n + 1 WHERE id = {tid * per + i + 1}"

    def upd_s(tid):
        rnd = random.Random(900 + tid)
        return lambda i: f"UPDATE w SET s = '{val(rnd)}' WHERE id = {tid * per + i + 1}"

    phases = [("insert", per, ins, "INSERT"), ("update", per, upd, "UPDATE")]
    if spill:
        phases.append(("update_spilled", per, upd_s, "UPDATE"))
    return phases


def width_of(cell):
    return 16 if cell == "SP" else int(cell[1:])


def width_cell(a, cell, dur):
    run = F.fresh(a, f"{cell}-{dur}")
    srv = F.server(a, run, 1, dur, {})
    F.LIVE.append(srv)
    srv.conn.query(f"CREATE TABLE w (id int64, k int64, n int64, s varchar({width_of(cell)})) BTREE")
    res = {"cell": cell, "arm": "spike", "dur": dur, "engine": "kds", "phases": {},
           "load": loadavg(), "builders": builders()}
    for name, per, maker, tag in width_phases(cell):
        s0 = snapshot(a.port, 1)

        def make(tid, maker=maker, tag=tag):
            stmt = maker(tid)
            return lambda c, i: c.query(stmt(i))[0].startswith(tag)
        took, bad = run_clients(CLIENTS, per, lambda: kwp.Connection("127.0.0.1", a.port, timeout=300), make)
        s1 = snapshot(a.port, 1)
        res["phases"][name] = {"rows": per * CLIENTS - bad, "bad": bad, "window_s": took, "d": delta(s0, s1)}
    srv.stop()
    shutil.rmtree(run, ignore_errors=True)
    return res


def s5_cell(a, cores, dur):
    run = F.fresh(a, f"S5_{cores}-{dur}")
    srv = F.server(a, run, cores, dur, {})
    F.LIVE.append(srv)
    status, out_json = os.path.join(run, "status"), os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "kds", "--kds", f"127.0.0.1:{a.port}", "--kds-durability", dur,
           "--scenario", "s5", "--seed", "5", "--set", "seconds=20", "--set", "alone=50", "--set", "warmup=5",
           "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
    load, bld = loadavg(), builders()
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
    try:
        eq = json.load(open(out_json))
    except (OSError, ValueError):
        eq = {}
    srv.stop()
    mix = next((ph for ph in eq.get("phases", []) if ph.get("name") == "mix"), {})
    res = {"cell": f"S5_{cores}", "arm": "spike", "dur": dur, "engine": "kds", "eq_rc": p.returncode,
           "load": load, "builders": bld,
           # eqbench's phase record (`stats.rs` `PhaseOut`): the client's latency, whole and by
           # transaction kind, and its throughput. GA-S3 reads them; S0's runs kept `wall_s` only.
           "mix": {k: mix.get(k) for k in ("wall_s", "throughput_ops", "latency", "kinds", "rows", "errors")
                   if k in mix},
           "checks": eq.get("checks"), "d": delta(s0, s1) if s0 and s1 else None}
    shutil.rmtree(run, ignore_errors=True)
    return res


# ---- PostgreSQL 18, at its defaults ---------------------------------------

PG_NAME = "eq-pg"


def pg_conn(port):
    return pg_wire.PgConnection(host="127.0.0.1", port=port, user="postgres", database="bench")


def pg_snap(port):
    c = pg_conn(port)
    try:
        lsn = c.scalar("SELECT pg_current_wal_insert_lsn()").decode()
        rec, fpi, nbytes = c.fetch("SELECT wal_records, wal_fpi, wal_bytes FROM pg_stat_wal")[0][0][:3]
        commits = c.scalar("SELECT xact_commit FROM pg_stat_database WHERE datname = 'bench'")
    finally:
        c.close()
    return {"lsn": lsn, "wal_records": int(rec), "wal_fpi": int(fpi), "wal_bytes": int(nbytes),
            "commits": int(commits), "t": time.time()}


def pg_waldump(port, a, b):
    c = pg_conn(port)
    try:
        datadir = c.scalar("SHOW data_directory").decode()
    finally:
        c.close()
    out = {}
    for mode in ("rmgr", "record"):
        flag = "--stats" if mode == "rmgr" else "--stats=record"
        r = subprocess.run(["podman", "exec", PG_NAME, "pg_waldump", flag, "-p", f"{datadir}/pg_wal",
                            "-s", a["lsn"], "-e", b["lsn"]], capture_output=True, text=True)
        out[mode] = r.stdout if r.returncode == 0 else f"rc={r.returncode} {r.stderr[-400:]}"
    return out


def pg_delta(port, a, b):
    d = {k: b[k] - a[k] for k in ("wal_records", "wal_fpi", "wal_bytes", "commits")}
    d["start_lsn"], d["end_lsn"] = a["lsn"], b["lsn"]
    d["waldump"] = pg_waldump(port, a, b)
    return d


def pg_down():
    subprocess.run([os.path.join(HERE, "eqbench", "servers.sh"), "pg-down"],
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


def pg_up(port):
    # `pg-up` refuses a held port before it removes the last cell's container.
    pg_down()
    for _ in range(100):
        if subprocess.run(["ss", "-ltn"], capture_output=True, text=True).stdout.find(f":{port} ") < 0:
            break
        time.sleep(0.1)
    subprocess.run([os.path.join(HERE, "eqbench", "servers.sh"), "pg-up", str(port)], check=True,
                   stdout=subprocess.DEVNULL)


def pg_width_cell(a, cell):
    pg_up(a.pg_port)
    c = pg_conn(a.pg_port)
    c.query(f"CREATE TABLE w (id bigint PRIMARY KEY, k bigint NOT NULL, n bigint NOT NULL, "
            f"s varchar({max(width_of(cell), 200)}) NOT NULL)")
    c.close()
    res = {"cell": cell, "arm": "pg18", "dur": "default", "engine": "pg", "phases": {},
           "load": loadavg(), "builders": builders()}
    for name, per, maker, tag in width_phases(cell):
        s0 = pg_snap(a.pg_port)

        def make(tid, maker=maker, tag=tag):
            stmt = maker(tid)
            return lambda c, i: c.query(stmt(i))[0].startswith(tag)
        took, bad = run_clients(CLIENTS, per, lambda: pg_conn(a.pg_port), make)
        s1 = pg_snap(a.pg_port)
        res["phases"][name] = {"rows": per * CLIENTS - bad, "bad": bad, "window_s": took,
                               "d": pg_delta(a.pg_port, s0, s1)}
    return res


def pg_s5_cell(a):
    pg_up(a.pg_port)
    run = F.fresh(a, "S5-pg")
    status, out_json = os.path.join(run, "status"), os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "pg", "--pg", f"host=127.0.0.1 port={a.pg_port} user=postgres dbname=bench",
           "--scenario", "s5", "--seed", "5", "--set", "seconds=20", "--set", "alone=50", "--set", "warmup=5",
           "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
    load, bld = loadavg(), builders()
    p = subprocess.Popen(cmd, stdout=open(os.path.join(run, "eq.out"), "w"), stderr=subprocess.STDOUT)
    s0 = s1 = None
    while p.poll() is None:
        try:
            st = open(status).read()
        except OSError:
            st = ""
        if s0 is None and "phase mix" in st:
            s0 = pg_snap(a.pg_port)
        elif s0 is not None and s1 is None and "phase mix" not in st:
            s1 = pg_snap(a.pg_port)
        time.sleep(0.05)
    if s0 is not None and s1 is None:
        s1 = pg_snap(a.pg_port)
    try:
        eq = json.load(open(out_json))
    except (OSError, ValueError):
        eq = {}
    mix = next((ph for ph in eq.get("phases", []) if ph.get("name") == "mix"), {})
    res = {"cell": "S5", "arm": "pg18", "dur": "default", "engine": "pg", "eq_rc": p.returncode,
           "load": load, "builders": bld,
           "mix": {k: mix.get(k) for k in ("ops", "wall_s", "ops_per_s", "latency_us", "counts", "errors")
                   if k in mix},
           "checks": eq.get("checks"), "d": pg_delta(a.pg_port, s0, s1) if s0 and s1 else None}
    shutil.rmtree(run, ignore_errors=True)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cells", default="S5_1,S5_4,W16,W64,W256,SP")
    ap.add_argument("--durs", default="group,strict")
    ap.add_argument("--pg-port", type=int, default=0)
    ap.add_argument("--engines", default="kds,pg")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    cells = a.cells.split(",")
    with open(a.out, "a") as out:
        def emit(r):
            r["t"] = time.time()
            out.write(json.dumps(r, default=str) + "\n")
            out.flush()
            S.log(a.workdir, f"{r['cell']} {r['arm']} {r['dur']} done")
        if "kds" in a.engines.split(","):
            for cores in (1, 4):
                if f"S5_{cores}" in cells:
                    for dur in a.durs.split(","):
                        emit(s5_cell(a, cores, dur))
            for cell in ("W16", "W64", "W256", "SP"):
                if cell in cells:
                    for dur in a.durs.split(","):
                        emit(width_cell(a, cell, dur))
        if "pg" in a.engines.split(",") and a.pg_port:
            try:
                if "S5_1" in cells or "S5_4" in cells:
                    emit(pg_s5_cell(a))
                for cell in ("W16", "W64", "W256", "SP"):
                    if cell in cells:
                        emit(pg_width_cell(a, cell))
            finally:
                pg_down()
    S.log(a.workdir, "ALL DONE")


if __name__ == "__main__":
    try:
        main()
    finally:
        for srv in F.LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()
