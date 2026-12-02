#!/usr/bin/env python3
"""FY-S0's measurement (`instructions/v3.2.0/workorder-fy-packed-split.md` §5).

    fy_s0.py --bin BIN --eqbench EQ --workdir DIR --port P --out RUNS.jsonl [--cells IB,AI,RI,WR,S5_1,S5_4]

One binary: the measured commit plus FY-S0's spike, never landed. Arms:
`off` sets `KDS_FY_SPLIT_VERBATIM=1` (every split is kind 30, the engine as
it is); `pack` writes the packed split (kind 37). `KDS_FY_ROLES=1` on the
`pack` arm's `strict` runs logs each split page's role, packed size and pack
time to the server's stderr (`FYROLE` lines), so those runs carry the log
line's cost and the `group` runs are the clean comparison (FY-Q1).

FY-S3's close passes `--bin-off`: two builds, no spike - `off` is the base
commit's binary, `pack` the close's, no environment switch on either, and
every `strict` run as clean as a `group` one.

Cells: IB the online index build over a 100K table (one core); AI a 4-client
named-key ascending insert; RI a 4-client random-key insert; WR a 4-client
ascending insert of wide random rows (pages that do not pack); S5_1 and S5_4
eqbench's scenario 5 mix at one core and four. Each cell takes, per arm and
durability: the whole log's bytes (`wal_append_lsn`'s delta), the rows
written, the commit wait (`commit.wal_flush`'s count, time and log2
histogram), the roll-blocked tallies, the split kinds' bytes and every
record kind's bytes (the spike's `wal_kind<n>_*`), summed over cores. Every
run is its cell's only run at its arm and durability, so each is its own
last run and collects its waits (`ash_interval_ms = 100`, bench/README.md).
"""
import argparse, json, os, random, shutil, string, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import db_close as D  # noqa: E402
import dh_s0 as S  # noqa: E402
import sys_meta  # noqa: E402

META = ["wal_append_lsn", "commits", "wal_roll_blocked_waits", "wal_roll_blocked_wait_us",
        "wal_split_records", "wal_split_bytes", "wal_packed_split_records", "wal_packed_split_bytes",
        "wal_syncs", "wal_sync_calls"]


def rows(conn, sql):
    f, rs, _, _ = conn.execute(sql)
    names = [x["name"] for x in f]
    return [{n: kwp.render_value(fd, v) for n, fd, v in zip(names, f, r)} for r in rs]


def meta_of(conn):
    _, rs, tag, _ = conn.execute("SHOW META")
    return sys_meta.numeric(sys_meta.from_rows(rs, tag))


def every_core(port, cores, tries=400):
    out = {}
    for _ in range(tries):
        c = kwp.Connection("127.0.0.1", port, timeout=60)
        try:
            m = meta_of(c)
        finally:
            c.close()
        out.setdefault(str(m.get("core")), m)
        if len(out) >= cores:
            return out
    # A core not read is a per-core sum short by its share, with no error.
    raise SystemExit(f"SHOW META reached {sorted(out)} of {cores} cores in {tries} connections")


def snapshot(port, cores):
    metas = every_core(port, cores)
    c = kwp.Connection("127.0.0.1", port, timeout=60)
    try:
        ws = [r for r in rows(c, "SELECT * FROM sys.wait_stats") if r.get("core") == "NULL"]
        hist = {}
        for r in rows(c, "SELECT * FROM sys.wait_histogram"):
            if r["event"] == "commit.wal_flush":
                hist[r["bucket"]] = hist.get(r["bucket"], 0) + int(r["count"])
        # The ring holds every sample since the start: the window is the
        # samples after the first snapshot's newest (`delta`).
        ash = rows(c, "SELECT sample_ts_us, core, state, event, class FROM sys.ash")
    finally:
        c.close()
    total = {}
    for m in metas.values():
        for k, v in m.items():
            if k in META or k.startswith("wal_kind") or "roll_blocked" in k or k.startswith("wal_roll"):
                total[k] = total.get(k, 0) + v
    # The append LSN is the instance's one stream's: every core reads the same word.
    total["wal_append_lsn"] = max(m.get("wal_append_lsn", 0) for m in metas.values())
    # Stream totals and `contention_*` print on every core: kept as one core's too.
    one = metas.get("0") or next(iter(metas.values()))
    total.update({"one_" + k: v for k, v in one.items() if "roll" in k})
    return {"t": time.time(), "cores_read": sorted(metas), "meta": total,
            "waits": {r["event"]: {"count": int(r["count"]), "total_us": int(r["total_us"])} for r in ws},
            "flush_hist": hist, "ash_mark": max((int(r["sample_ts_us"]) for r in ash), default=0),
            "ash": ash}


def delta(a, b):
    d = {k: b["meta"].get(k, 0) - a["meta"].get(k, 0) for k in set(a["meta"]) | set(b["meta"])}
    w = {}
    for ev in set(a["waits"]) | set(b["waits"]):
        x, y = a["waits"].get(ev, {"count": 0, "total_us": 0}), b["waits"].get(ev, {"count": 0, "total_us": 0})
        if y["count"] - x["count"]:
            w[ev] = {"count": y["count"] - x["count"], "total_us": y["total_us"] - x["total_us"]}
    h = {k: b["flush_hist"].get(k, 0) - a["flush_hist"].get(k, 0) for k in b["flush_hist"]}
    return {"meta": {k: v for k, v in d.items() if v}, "waits": w,
            "flush_hist": {k: v for k, v in h.items() if v},
            "ash": [r for r in b["ash"] if int(r["sample_ts_us"]) > a["ash_mark"]]}


def port_free(port):
    import socket
    with socket.socket() as so:
        so.settimeout(0.2)
        if so.connect_ex(("127.0.0.1", port)) == 0:
            raise SystemExit(f"port {port} is already served: a stale server would be measured")


def server(a, run, cores, dur, env, frames=65536, arm="pack"):
    port_free(a.port)
    data, conf = os.path.join(run, "run.db"), os.path.join(run, "run.conf")
    with open(conf, "w") as f:
        f.write(S.conf_text(data, a.port, cores, dur, frames, "ash_interval_ms = 100\n", run, "run"))
    # FY-S3's A/B: `--bin-off` is the base build, the `off` arm's binary.
    binary = a.bin_off if (arm == "off" and a.bin_off) else a.bin
    return S.Srv(binary, data, conf, env, a.port, os.path.join(run, "run.stderr"))


def arm_env(a, arm, dur):
    if a.bin_off:
        return {}  # two builds: no spike switch in either
    if arm == "off":
        return {"KDS_FY_SPLIT_VERBATIM": "1"}
    return {"KDS_FY_ROLES": "1"} if dur == "strict" else {}


def roles(run):
    out = {}
    try:
        with open(os.path.join(run, "run.stderr")) as f:
            for line in f:
                if not line.startswith("FYROLE "):
                    continue
                p = line.split()
                kv = dict(x.split("=") for x in p[2:])
                r = out.setdefault(p[1], {"pages": 0, "packed_bytes": 0, "verbatim": 0, "ns": 0, "types": {}})
                r["pages"] += 1
                n = int(kv["packed"])
                if n == 0:
                    r["verbatim"] += 1
                r["packed_bytes"] += n if n else 8192
                r["ns"] += int(kv["ns"])
                r["types"][kv["type"]] = r["types"].get(kv["type"], 0) + 1
    except OSError:
        pass
    return out


def fresh(a, name):
    run = os.path.join(a.workdir, "run", name)
    shutil.rmtree(run, ignore_errors=True)
    os.makedirs(run)
    return run


WIDE = 200
LIVE = []  # every server started, killed on the way out whatever happened


def load_cell(a, cell, arm, dur):
    """AI / RI / WR: 4 clients, 15 s, a fresh volume at one core."""
    run = fresh(a, f"{cell}-{arm}-{dur}")
    srv = server(a, run, 1, dur, arm_env(a, arm, dur), arm=arm)
    LIVE.append(srv)
    if cell == "WR":
        srv.conn.query(f"CREATE TABLE i (id int64, v int64, w varchar({WIDE + 16})) BTREE")
    else:
        srv.conn.query("CREATE TABLE i (id int64, v int64, w int64) BTREE")
    counter, lock = [0], threading.Lock()

    def make(tid):
        rnd = random.Random(7000 + tid)
        alpha = string.ascii_letters + string.digits

        def one(c):
            if cell == "RI":
                k = rnd.randint(1, 2**40)
            else:
                with lock:
                    counter[0] += 1
                    k = counter[0]
            if cell == "WR":
                body = "".join(rnd.choice(alpha) for _ in range(WIDE))
                return c.query(f"INSERT INTO i VALUES ({k}, {k}, '{body}')")
            return c.query(f"INSERT INTO i VALUES ({k}, {k}, {k})")
        return one, "INSERT"

    s0 = snapshot(a.port, 1)
    bad = [0]
    t0 = time.time()
    conns, ths, lats = D.drive_lat(make, 4, a.port, 15, bad)
    for t in ths:
        t.join()
    window = time.time() - t0
    for c in conns:
        c.close()
    s1 = snapshot(a.port, 1)
    srv.stop()
    lat = sorted(x for L in lats for x in L)
    q = lambda p: lat[min(len(lat) - 1, int(p * len(lat)))] * 1e3 if lat else None  # noqa: E731
    res = {"cell": cell, "arm": arm, "dur": dur, "window_s": window, "rows": len(lat) - bad[0], "bad": bad[0],
           "client_ms": {"p50": q(.5), "p95": q(.95), "p99": q(.99)}, "d": delta(s0, s1), "roles": roles(run)}
    shutil.rmtree(run, ignore_errors=True)
    return res


def ib_cell(a, arm):
    run = fresh(a, f"IB-{arm}")
    srv = server(a, run, 1, "group", arm_env(a, arm, "group"), arm=arm)
    LIVE.append(srv)
    srv.conn.query("CREATE TABLE t (id int64, v int64, w int64) BTREE")
    rnd = random.Random(11)
    for base in range(0, 100000, 1000):
        vals = ",".join(f"({i}, {rnd.randint(1, 10**9)}, {i})" for i in range(base + 1, base + 1001))
        srv.conn.query(f"INSERT INTO t VALUES {vals}")
    s0 = snapshot(a.port, 1)
    t0 = time.time()
    tag, _, _, err = srv.conn.query("CREATE INDEX t_v ON t (v)")
    build_s = time.time() - t0
    s1 = snapshot(a.port, 1)
    srv.stop()
    res = {"cell": "IB", "arm": arm, "dur": "group", "build_tag": tag, "build_err": err, "build_s": build_s,
           "rows": 100000, "d": delta(s0, s1), "roles": roles(run)}
    shutil.rmtree(run, ignore_errors=True)
    return res


def s5_cell(a, cores, arm, dur):
    run = fresh(a, f"S5_{cores}-{arm}-{dur}")
    srv = server(a, run, cores, dur, arm_env(a, arm, dur), arm=arm)
    LIVE.append(srv)
    status = os.path.join(run, "status")
    out_json = os.path.join(run, "eq.json")
    cmd = [a.eqbench, "--engine", "kds", "--kds", f"127.0.0.1:{a.port}", "--kds-durability", dur,
           "--scenario", "s5", "--seed", "5", "--set", "seconds=20", "--set", "alone=50", "--set", "warmup=5",
           "--set", "terminals=8", "--no-profile", "--status", status, "--json", out_json]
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
    res = {"cell": f"S5_{cores}", "arm": arm, "dur": dur, "eq_rc": p.returncode,
           "mix": {k: mix.get(k) for k in ("ops", "wall_s", "ops_per_s", "latency_us", "counts", "errors")
                   if k in mix},
           "eq_keys": sorted(eq.keys()), "checks": eq.get("checks"),
           "d": delta(s0, s1) if s0 and s1 else None, "roles": roles(run)}
    if not res["mix"]:
        res["eq_raw_phases"] = [{k: v for k, v in ph.items() if k != "ops_detail"} for ph in eq.get("phases", [])][-1:]
    shutil.rmtree(run, ignore_errors=True)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--bin-off", default="", help="the off arm's binary (FY-S3: the base build)")
    ap.add_argument("--eqbench", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--cells", default="IB,AI,RI,WR,S5_1,S5_4")
    ap.add_argument("--durs", default="group,strict")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    cells = a.cells.split(",")
    with open(a.out, "a") as out:
        def emit(r):
            r["t"] = time.time()
            out.write(json.dumps(r, default=str) + "\n")
            out.flush()
            S.log(a.workdir, f"{r['cell']} {r['arm']} {r['dur']} done")
        for arm in ("off", "pack"):
            if "IB" in cells:
                emit(ib_cell(a, arm))
        for cell in ("AI", "RI", "WR"):
            if cell in cells:
                for dur in a.durs.split(","):
                    for arm in ("off", "pack"):
                        emit(load_cell(a, cell, arm, dur))
        for cores in (1, 4):
            if f"S5_{cores}" in cells:
                for dur in a.durs.split(","):
                    for arm in ("off", "pack"):
                        emit(s5_cell(a, cores, arm, dur))
    S.log(a.workdir, "ALL DONE")


if __name__ == "__main__":
    try:
        main()
    finally:
        for srv in LIVE:
            if srv.proc.poll() is None:
                srv.proc.kill()
