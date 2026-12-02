#!/usr/bin/env python3
"""FD-S1's measurement (`instructions/v3.2.0/workorder-fd-log-volume-and-replay-range.md`).

    fd_s1.py --bin BUILD/kds_server --workdir DIR --port P --out RUNS.jsonl [--rounds 5] [--cells R,V,S]

One binary, the measured commit plus the measurement-only patch that, under
`KDS_FD_PACK_ALL=1`, sends `storage::LogFullPageImage`'s pages through the
packing `WalManager::LogPageImage` (unset, the binary is the commit's). Cells:

  R  the replay range at eight cores (FD-Q1): `dh_close.py`'s recovery cell -
     update-lit 100K, 8 cores x 8 clients, `group`, `--rsecs` of load,
     `kill -9`, a timed mount - with every core's `SHOW META` read before
     the kill (the id windows, the in-flight peaks, core 0's sync totals),
     and the WAL directory's segment files counted at the kill.
  V  the whole-page kinds' volume (FD-Q2), one core: `CREATE INDEX` over the
     100K table, arms `off` and `pack`; and a named-key ascending insert
     load whose log is the append splits'.
  S  the in-flight table under skew (KG-139): four cores, so one batch core
     (core 0), 1,100 `analytic` sessions each holding a write transaction;
     the peak and the core holding it, and the sessions a full table held.
"""
import argparse, json, os, shutil, signal, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import db_close as D  # noqa: E402
import db_s0_premise as P  # noqa: E402
import dh_s0 as S  # noqa: E402
import sys_meta  # noqa: E402

KINDS = ["wal_image_records", "wal_image_bytes", "wal_packed_image_records", "wal_packed_image_bytes",
         "wal_split_records", "wal_split_bytes", "wal_packed_split_records", "wal_packed_split_bytes",
         "wal_append_lsn"]  # a split is either kind since FY: sum the two


def full_meta(conn):
    _, rows, tag, _ = conn.execute("SHOW META")
    return sys_meta.numeric(sys_meta.from_rows(rows, tag))


def every_core(port, cores, tries=200):
    """{core: meta}, one connection a try until every core has answered."""
    out = {}
    for _ in range(tries):
        c = kwp.Connection("127.0.0.1", port, timeout=60)
        try:
            m = full_meta(c)
        finally:
            c.close()
        out.setdefault(str(m.get("core")), m)
        if len(out) >= cores:
            break
    return out


def server(a, run, cores, frames, env, tag="run"):
    data, conf = os.path.join(run, "run.db"), os.path.join(run, "run.conf")
    with open(conf, "w") as f:
        f.write(S.conf_text(data, a.port, cores, "group", frames, "", run, tag))
    return S.Srv(a.bin, data, conf, env, a.port, os.path.join(run, tag + ".stderr")), data


def fresh_run(a, name, rows=100000, frames=65536):
    snap = S.ensure_snapshot(a, "update-lit", rows, frames)
    run = os.path.join(a.workdir, "run", name)
    S.copy_snapshot(snap, run)
    return run


def walsize(data):
    return sum(os.path.getsize(os.path.join(dp, f)) for dp, _, fs in os.walk(data + ".wal") for f in fs)


def cell_r(a, i):
    run = fresh_run(a, f"R{i}")
    srv, data = server(a, run, 8, 65536, {})
    args = S.Args()
    args.clients = 8
    _, _, make = P.workload("update-lit", 100000, args)
    bad = [0]
    t0 = time.time()
    conns, ths, lats = D.drive_lat(make, 8, a.port, a.rsecs, bad)
    for t in ths:
        t.join()
    t1 = time.time()
    for c in conns:
        c.close()
    metas = every_core(a.port, 8)
    ck = P.checkpoints(srv.conn)
    wal_bytes = walsize(data)
    wal_files = sum(len(fs) for _, _, fs in os.walk(data + ".wal"))
    srv.conn.close()
    srv.proc.send_signal(signal.SIGKILL)
    srv.proc.wait()
    srv.err.close()
    srv2, _ = server(a, run, 8, 65536, {}, "mount")
    after = every_core(a.port, 8).get("0", {})  # the mount's recovery fields are core 0's
    _, rr, _, _ = srv2.conn.execute("SELECT COUNT(*) FROM t")
    srv2.stop()
    c0 = metas.get("0", {})
    res = {"cell": "R", "round": i, "window_s": t1 - t0, "statements": sum(len(L) for L in lats), "bad": bad[0],
           "mount_s": srv2.mount_s,
           "recovery": {k: v for k, v in after.items() if k.startswith("recovery_")},
           "wal_dir_bytes_at_kill": wal_bytes, "wal_files_at_kill": wal_files, "wal_dir_bytes_after_mount": walsize(data),
           "wal_sync_calls": c0.get("wal_sync_calls"), "wal_sync_segments": c0.get("wal_sync_segments"),
           "wal_sync_synced": c0.get("wal_sync_synced"), "wal_syncs": c0.get("wal_syncs"),
           "ckpt_by_core": {}, "cores_read": sorted(metas),
           "per_core": {k: {f: m.get(f) for f in ("txn_windows", "txn_window_burns", "txn_window_burned_ids",
                                                   "inflight_high_water", "commits")} for k, m in metas.items()},
           "inflight_high_water_max": c0.get("inflight_high_water_max"),
           "count_after": int.from_bytes(rr[0][0], "little", signed=True) if rr else None}
    for x in ck:
        res["ckpt_by_core"][str(x["core"])] = res["ckpt_by_core"].get(str(x["core"]), 0) + 1
    shutil.rmtree(run, ignore_errors=True)
    return res


def cell_v(a, i, arm):
    env = {"KDS_FD_PACK_ALL": "1"} if arm == "pack" else {}
    run = fresh_run(a, f"V{i}{arm}")
    srv, data = server(a, run, 1, 65536, env)
    m0 = full_meta(srv.conn)
    t0 = time.time()
    tag, _, _, err = srv.conn.query("CREATE INDEX t_v ON t (v)")
    build_s = time.time() - t0
    m1 = full_meta(srv.conn)
    # the insert load's own table, appended to by issued keys: its log is the append splits'
    args = S.Args()
    args.clients = 4
    setup, _, make = P.workload("insert", 0, args)
    setup(srv.conn)
    bad = [0]
    conns, ths, lats = D.drive_lat(make, 4, a.port, 15, bad)
    for t in ths:
        t.join()
    for c in conns:
        c.close()
    m2 = full_meta(srv.conn)
    srv.stop()
    shutil.rmtree(run, ignore_errors=True)
    d = lambda x, y: {k: (y.get(k) or 0) - (x.get(k) or 0) for k in KINDS}  # noqa: E731
    return {"cell": "V", "round": i, "arm": arm, "build_tag": tag, "build_err": err, "build_s": build_s,
            "index_build": d(m0, m1), "insert_load": d(m1, m2), "inserts": sum(len(L) for L in lats),
            "bad": bad[0]}


def cell_s(a, i, sessions=1100):
    run = fresh_run(a, f"S{i}")
    srv, data = server(a, run, 4, 65536, {})
    conns, outcome, lock = [], {}, threading.Lock()

    def hold(k):
        c = kwp.Connection("127.0.0.1", a.port, timeout=30)
        with lock:
            conns.append(c)
        try:
            c.query("SET PRIORITY analytic")
            c.query("BEGIN")
            t, _, _, err = c.query(f"UPDATE t SET w = {k} WHERE id = {k}")
            r = "ok" if t.startswith("UPDATED") else (err or t)[:60]
        except Exception as e:  # noqa
            r = "exc:" + type(e).__name__
        with lock:
            outcome[r] = outcome.get(r, 0) + 1

    ths = []
    for k in range(1, sessions + 1):
        t = threading.Thread(target=hold, args=(k,))
        t.start()
        ths.append(t)
    for t in ths:
        t.join(60)
    time.sleep(1)
    metas = every_core(a.port, 4)  # core 0 is the batch core here and may not answer: the max names it
    any_meta = next(iter(metas.values()), {})
    _, ws, _, _ = srv.conn.execute("SELECT * FROM sys.wait_stats")
    slot = [repr(r) for r in ws if "txn_slot" in repr(r)]
    for c in conns:
        try:
            c.query("ROLLBACK")
            c.close()
        except Exception:  # noqa
            pass
    srv.stop()
    shutil.rmtree(run, ignore_errors=True)
    return {"cell": "S", "round": i, "sessions": sessions, "outcome": outcome,
            "per_core_high_water": {k: m.get("inflight_high_water") for k, m in metas.items()},
            "inflight_high_water_max": any_meta.get("inflight_high_water_max"),
            "inflight_high_water_core": any_meta.get("inflight_high_water_core"),
            "txn_slot_waits": slot}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--rsecs", type=float, default=50)
    ap.add_argument("--cells", default="R,V,S")
    a = ap.parse_args()
    os.makedirs(a.workdir, exist_ok=True)
    cells = a.cells.split(",")
    with open(a.out, "a") as out:
        def emit(r):
            r["t"] = time.time()
            out.write(json.dumps(r, default=str) + "\n")
            out.flush()
            S.log(a.workdir, f"{r['cell']} {r['round']} {r.get('arm', '')} done")
        if "V" in cells:
            for i in range(2):
                for arm in ("off", "pack"):
                    emit(cell_v(a, i, arm))
        if "S" in cells:
            emit(cell_s(a, 0))
        if "R" in cells:
            for i in range(a.rounds):
                emit(cell_r(a, i))
    S.log(a.workdir, "ALL DONE")


if __name__ == "__main__":
    main()
