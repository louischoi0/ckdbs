#!/usr/bin/env python3
"""ED's close, cell 2: a restore's wall time against the log it replays.

    ed_restore_time.py --server BIN --work DIR --port P [--rows 20000]
                       [--short 2] [--long 40] [--clients 4] [--reps 3] [--out OUT.json]

One server is loaded with --rows rows. Two path B base backups are taken of it
(BACKUP START, BACKUP COPY, STOP) while --clients connections write
(70% INSERT, 30% UPDATE, tools/br_drill.py's Workload): the writers keep running
for --short and --long seconds after the data copy ends, so the two backups'
[start_lsn, stop_lsn] logs differ in length. Each is then restored --reps times
with `kds_server --restore-from <dir> --restore-only` into a fresh target and the
wall time of that process is recorded beside the manifest's log bytes.
"""
import argparse, json, os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import br_drill as B  # noqa: E402


def manifest(path):
    out = {}
    with open(os.path.join(path, "backup_manifest")) as f:
        txt = f.read()
    try:
        m = json.loads(txt)
        for k in ("start_lsn", "stop_lsn", "path", "backup_id"):
            out[k] = m.get(k)
    except ValueError:
        for line in txt.splitlines():
            for sep in ("=", ":"):
                if sep in line:
                    k, v = line.split(sep, 1)
                    out.setdefault(k.strip().strip('"'), v.strip().strip('",'))
                    break
    return out


def take(server, ws, name, target, hold):
    conn = server.conn()
    r = B.fields(conn.send_command(f"BACKUP START '{name}'"))
    assert "backup_id" in r, r
    c = conn.send_command(f"BACKUP COPY TO '{target}'")
    assert c.startswith("OK"), c
    while B.fields(conn.send_command("BACKUP STATUS")).get("copying") != "0":
        time.sleep(0.2)
    time.sleep(hold)
    stop = conn.send_command(f"BACKUP STOP TO '{target}'")
    assert stop.startswith("OK"), stop
    while True:
        s = B.fields(conn.send_command("BACKUP STATUS"))
        if s.get("state") == "idle" and s.get("last_id") == r["backup_id"]:
            assert s.get("last_outcome") == "done", s
            break
        time.sleep(0.3)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--rows", type=int, default=20000)
    ap.add_argument("--short", type=float, default=2)
    ap.add_argument("--long", type=float, default=40)
    ap.add_argument("--clients", type=int, default=4)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--out")
    a = ap.parse_args()
    binary = os.path.abspath(a.server)
    shutil.rmtree(a.work, ignore_errors=True)
    os.makedirs(a.work)
    src = B.Server(binary, os.path.join(a.work, "src"), a.port).start()
    conn = src.conn()
    conn.send_command("CREATE TABLE t (id int64, v int64)")
    for lo in range(1, a.rows + 1, 500):
        vals = ",".join(f"({i},{i})" for i in range(lo, min(lo + 500, a.rows + 1)))
        conn.send_command(f"INSERT INTO t VALUES {vals}")
    conn.send_command("SYNC")
    ws = [B.Workload(src, a.rows + 1 + k * 10_000_000) for k in range(a.clients)]
    results = []
    for w in ws:
        w.thread.start()
    try:
        for name, hold in (("short", a.short), ("long", a.long)):
            target = os.path.join(a.work, name)
            take(src, ws, name, target, hold)
            m = manifest(target)
            nbytes = int(m["stop_lsn"]) - int(m["start_lsn"])
            times = []
            for rep in range(a.reps):
                t0 = time.monotonic()
                tgt, res = B.restore(binary, a.work, f"r-{name}-{rep}", target, a.port + 1)
                times.append(round(time.monotonic() - t0, 3))
                shutil.rmtree(os.path.join(a.work, f"r-{name}-{rep}"), ignore_errors=True)
            results.append({"backup": name, "hold_s": hold, "start_lsn": m["start_lsn"],
                            "stop_lsn": m["stop_lsn"], "log_bytes": nbytes, "restore_s": times})
            print(json.dumps(results[-1]), flush=True)
    finally:
        for w in ws:
            w.stop_flag.set()
        for w in ws:
            w.thread.join()
        src.stop()
    if a.out:
        json.dump(results, open(a.out, "w"), indent=1)


if __name__ == "__main__":
    main()
