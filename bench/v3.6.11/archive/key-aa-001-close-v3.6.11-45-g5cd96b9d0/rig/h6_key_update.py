#!/usr/bin/env python3
"""KEY-AA-001 H6: a key UPDATE against its DELETE and its INSERT in one transaction.

One server (cores = 1, durability = group, ash_interval_ms = 100), one btree
relation of --rows rows keyed 1000 apart, one closed-loop session. Blocks of
--seconds alternate U, D, U, D ...:

  U   UPDATE h6 SET id = <new> WHERE id = <old>                      (autocommit)
  D   BEGIN; DELETE FROM h6 WHERE id = <old>;
      INSERT INTO h6 VALUES (<new>, a, b, c); COMMIT

Both move one row to a free key inside its own 1000-key band, so the two arms
leave the same shape behind (a tombstone at the old key, the row at the new).
Per block: transactions, latency percentiles per transaction (client wall
clock: U is one round trip, D is four), server CPU a transaction
(/proc/<pid>/task/*/schedstat), sys.wait_stats' delta and sys.ash's samples.

    h6_key_update.py --bin B --workdir D --port P --tools T --out OUT.json
"""
import argparse, glob, hashlib, json, os, random, shutil, subprocess, sys, time

ap = argparse.ArgumentParser()
ap.add_argument("--bin", required=True)
ap.add_argument("--workdir", required=True)
ap.add_argument("--port", type=int, required=True)
ap.add_argument("--tools", required=True, help="the ckdbs tools/ directory (kwp.py)")
ap.add_argument("--out", required=True)
ap.add_argument("--rows", type=int, default=20000)
ap.add_argument("--seconds", type=float, default=5.0)
ap.add_argument("--blocks", type=int, default=6, help="blocks an arm")
ap.add_argument("--server-cpus", default="0-3")
a = ap.parse_args()
sys.path.insert(0, a.tools)
import kwp  # noqa: E402


def host_state():
    busy = subprocess.run(["pgrep", "-a", "-f", "cc1plus|cmake --build|ctest"], capture_output=True, text=True).stdout.splitlines()
    return {"loadavg": open("/proc/loadavg").read().strip(), "builds": busy}


def cpu_ns(pid):
    t = 0
    for p in glob.glob(f"/proc/{pid}/task/*/schedstat"):
        try:
            t += int(open(p).read().split()[0])
        except OSError:
            pass
    return t


def pct(xs, p):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(p / 100.0 * len(xs)))]


def text(v):
    return v.decode() if isinstance(v, (bytes, bytearray)) else v


def rows_of(c, sql):
    rows, _, error = c.fetch(sql)
    if error:
        raise SystemExit(f"{sql}: {error}")
    return rows


def run(c, sql):
    tag, _, _, error = c.query(sql)
    if error:
        raise SystemExit(f"{sql}: {error}")
    return tag


shutil.rmtree(a.workdir, ignore_errors=True)
os.makedirs(a.workdir)
conf = os.path.join(a.workdir, "h6.conf")
open(conf, "w").write(f"data_file = {a.workdir}/h6.db\nport = {a.port}\nlisten_address = 127.0.0.1\ncores = 1\nreactor_cpus = 0\n"
                      f"durability = group\nbuffer_pool_frames = 131072\nlog_file = h6.log\nlog_dir = {a.workdir}\n"
                      f"log_level = warn\nash_interval_ms = 100\n")
err = open(os.path.join(a.workdir, "h6.stderr"), "w")
proc = subprocess.Popen(["taskset", "-c", a.server_cpus, a.bin, "--config", conf], stdout=err, stderr=subprocess.STDOUT)
out = {"bin": a.bin, "bin_sha256": hashlib.sha256(open(a.bin, "rb").read()).hexdigest(), "conf": open(conf).read(),
       "rows": a.rows, "seconds": a.seconds, "blocks_an_arm": a.blocks, "server_cpus": a.server_cpus,
       "client_cpus": sorted(os.sched_getaffinity(0)), "host_before": host_state(), "blocks": []}
try:
    deadline = time.time() + 30
    while True:
        try:
            c = kwp.Connection("127.0.0.1", a.port, timeout=300)
            break
        except OSError:
            if time.time() > deadline or proc.poll() is not None:
                raise SystemExit("server did not listen")
            time.sleep(0.1)
    c.execute("CREATE TABLE h6 (id int64, a int64, b int64, c varchar(32)) BTREE")
    rng = random.Random(6)
    off = [0] * a.rows
    for i in range(0, a.rows, 500):
        c.execute("INSERT INTO h6 VALUES " + ",".join(f"({(k + 1) * 1000},{k},{k * 7},'row{k:08d}')" for k in range(i, min(a.rows, i + 500))))
    nxt = 0

    def move(arm):
        global nxt
        k = nxt % a.rows
        nxt += 1
        old = (k + 1) * 1000 + off[k]
        o2 = (off[k] + 1 + rng.randrange(998)) % 1000
        new = (k + 1) * 1000 + o2
        t0 = time.perf_counter()
        if arm == "U":
            run(c, f"UPDATE h6 SET id = {new} WHERE id = {old}")
        else:
            run(c, "BEGIN")
            run(c, f"DELETE FROM h6 WHERE id = {old}")
            run(c, f"INSERT INTO h6 VALUES ({new},{k},{k * 7},'row{k:08d}')")
            run(c, "COMMIT")
        dt = time.perf_counter() - t0
        off[k] = o2
        return dt

    for arm in ("U", "D"):  # warm both shapes, untimed
        for _ in range(500):
            move(arm)
    ash_seen = max([int(r[0]) for r in rows_of(c, "SELECT sample_ts_us FROM sys.ash")] or [0])
    for b in range(a.blocks):
        for arm in ("U", "D"):
            w0 = {(r[0], r[1]): (int(r[2]), int(r[3])) for r in rows_of(c, "SELECT event, class, count, total_us FROM sys.wait_stats")}
            sp0 = {r[0]: (int(r[1]), int(r[2])) for r in rows_of(c, "SELECT span, count, total_us FROM sys.commit_wait_spans")}
            hs = host_state()
            cpu0 = cpu_ns(proc.pid)
            lats = []
            t_end = time.perf_counter() + a.seconds
            t0 = time.perf_counter()
            while time.perf_counter() < t_end:
                lats.append(move(arm))
            wall = time.perf_counter() - t0
            cpu1 = cpu_ns(proc.pid)
            waits = {}
            for r in rows_of(c, "SELECT event, class, count, total_us FROM sys.wait_stats"):
                n0, u0 = w0.get((r[0], r[1]), (0, 0))
                if int(r[2]) - n0:
                    waits[f"{r[1]}/{r[0]}"] = {"count": int(r[2]) - n0, "total_us": int(r[3]) - u0}
            spans = {}
            for r in rows_of(c, "SELECT span, count, total_us FROM sys.commit_wait_spans"):
                n0, u0 = sp0.get(r[0], (0, 0))
                if int(r[1]) - n0:
                    spans[r[0]] = {"count": int(r[1]) - n0, "total_us": int(r[2]) - u0}
            ash = {}
            top = ash_seen
            for r in rows_of(c, "SELECT sample_ts_us, state, event, class, late FROM sys.ash"):
                ts = int(r[0])
                if ts > ash_seen:
                    key = f"{r[1]}|{r[3]}|{r[2]}"
                    ash[key] = ash.get(key, 0) + 1
                    top = max(top, ts)
            ash_seen = top
            n = len(lats)
            out["blocks"].append({"block": b + 1, "arm": arm, "txns": n, "wall_s": round(wall, 3), "tps": round(n / wall, 1),
                                  "lat_us": {f"p{p}": round(pct(lats, p) * 1e6, 1) for p in (0, 25, 50, 90, 99, 99.9, 100)},
                                  "mean_us": round(sum(lats) / n * 1e6, 1), "server_cpu_us_a_txn": round((cpu1 - cpu0) / 1e3 / n, 1),
                                  "waits": waits, "commit_spans": spans, "ash": ash, "host": hs})
            print(arm, b + 1, out["blocks"][-1]["tps"], out["blocks"][-1]["lat_us"]["p50"], out["blocks"][-1]["lat_us"]["p99"],
                  out["blocks"][-1]["server_cpu_us_a_txn"], flush=True)
    out["rows_at_end"] = rows_of(c, "SELECT COUNT(*) FROM h6")
    out["relation_stats"] = rows_of(c, "SELECT name, inserts, updates, deletes, purged, key_rebinds FROM sys.relation_stats WHERE name = 'h6'")
    out["meta"] = rows_of(c, "SELECT section, field, value FROM sys.meta")
    c.close()
finally:
    proc.terminate()
    try:
        proc.wait(30)
    except subprocess.TimeoutExpired:
        proc.kill()
    json.dump(out, open(a.out, "w"), indent=1)
