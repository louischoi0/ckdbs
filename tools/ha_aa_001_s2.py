#!/usr/bin/env python3
"""HA-AA-001-S2: what `wal_seal_interval_s` costs the primary under C02 (H4),
and what it brings to the archive when nobody writes.

    ha_aa_001_s2.py --server BIN --driver OLTPC --probe SYNCBENCH --work DIR --port P --out F.json
                    --only quiet|c02 [--cells 0,60,1,60w,0w,1w] [--seed 2] [--measure 45] [--rest 90]
    ha_aa_001_s2.py --report F.json

`quiet`  one commit on an 8-core server that then does nothing, `kill -9` some
         seconds later and a restore of a backup through the archive to
         `latest`: whether the commit is there with the key at 2 s and with it
         off. A check, not a measurement.
`c02`    the perf archive's C02 (1 warehouse, 16 terminals, `only-dlw`, server
         on CPUs 0-7, driver on 8-11) with `archive_dir` set, the key off, at
         60 s and at 1 s, in the order of `--cells`; one ending in `w` is read
         under ASH at 10 Hz. `DEV-GATED`: a cell starts after `--rest` idle
         seconds on a probe of 90 % of the rested one.
"""
import argparse, collections, json, os, shutil, signal, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ha_aa_001_s0 as s0  # noqa: E402
import kwp  # noqa: E402
from ckdbs_cli import ServerConnection  # noqa: E402
from dk_close import cpu_ns  # noqa: E402
from kds_backup import fields  # noqa: E402

META = ("wal_append_lsn", "wal_rolls", "wal_roll_hold_us", "wal_roll_hold_max_us", "wal_roll_body_hit",
        "wal_roll_body_waited", "wal_roll_body_inline", "wal_archived", "wal_archive_age_seals",
        "wal_archive_lag_segments", "wal_archive_failures")


def conf(root, port, archive, seal, extra=""):
    path = s0.conf(root, port, 131072, archive)
    with open(path, "a") as f:
        f.write(extra + (f"wal_seal_interval_s = {seal}\n" if seal else ""))
    return path


def stop(p):
    p.send_signal(signal.SIGTERM)
    p.wait()


def fetch(port, sql):
    c = kwp.Connection("127.0.0.1", port, timeout=60)
    got, rows, _tag, _n = c.execute(sql)
    c.close()
    return [[kwp.render_value(f, raw) for f, raw in zip(got, row)] for row in rows]


def quiet(a, w, out):
    for seal in (2, 0):
        root = f"{w}/quiet"
        shutil.rmtree(root, ignore_errors=True)
        os.makedirs(f"{root}/archive")
        cfg = conf(f"{root}/src", a.port, f"{root}/archive", seal)
        p, _ = s0.start(a.server, cfg, a.port)
        c = ServerConnection("127.0.0.1", a.port, timeout=60)
        say = lambda sql: c.send_command(sql)
        for sql in ("CREATE TABLE t (id int64 PRIMARY KEY, v int64)", "BACKUP START 'q'",
                    f"BACKUP COPY TO '{root}/base'"):
            assert not say(sql).startswith("ERR"), sql
        while fields(say("BACKUP STATUS")).get("copying") != "0":
            time.sleep(0.05)
        assert say(f"BACKUP STOP TO '{root}/base'").startswith("OK")
        while fields(say("BACKUP STATUS")).get("state") != "idle":
            time.sleep(0.05)
        time.sleep(5)  # past the seal of what came before the commit
        assert not say("INSERT INTO t VALUES (7, 70)").startswith("ERR")
        t0, before = time.monotonic(), int(s0.meta(a.port)["wal_append_lsn"]) // s0.SEG
        reached = None
        while time.monotonic() - t0 < 6 and reached is None:
            if any(int(f.rsplit("-", 1)[1][:-4]) >= before for f in os.listdir(f"{root}/archive")
                   if f.endswith(".log")):
                reached = time.monotonic() - t0
            time.sleep(0.02)
        p.kill()
        p.wait()
        rc = conf(f"{root}/r", a.port, None, 0)
        subprocess.run([a.server, "--config", rc, "--restore-from", f"{root}/base", "--restore-archive",
                        f"{root}/archive", "--restore-target", "latest", "--restore-only"], check=True,
                       capture_output=True)
        p, _ = s0.start(a.server, rc, a.port)
        rows = fetch(a.port, "SELECT id, v FROM t")
        stop(p)
        out["quiet"].append({"seal_s": seal, "archived_after_s": reached, "restored": rows})
        print(out["quiet"][-1], flush=True)
        shutil.rmtree(root)


def probe(a, w):
    r = subprocess.run(["taskset", "-c", "0-7", a.probe, w, "2", "4096", "200", "one"], capture_output=True, text=True)
    for line in r.stdout.splitlines():
        if '"hist"' in line:
            o = json.loads(line)
            return sum(o["hist"]) / (o["t1"] - o["t0"])
    raise SystemExit("the probe answered nothing: " + r.stdout + r.stderr)


def c02(a, w, out):
    base, conn = f"{w}/base", f"127.0.0.1:{a.port}:2"
    p, _ = s0.start(a.server, conf(base, a.port, None, 0), a.port)
    subprocess.run([a.driver, "load", "--engine", "kds", "--conn", conn, "--warehouses", "1", "--threads", "4",
                    "--seed", "1", "--kinds", s0.KINDS, "--out", f"{w}/load.json"], check=True)
    stop(p)
    time.sleep(a.rest)
    out["rested_syncs_per_s"] = probe(a, w)
    cells = a.cells.split(",")
    for r, cell in enumerate(cells):
        arm, last = int(cell.rstrip("w")), cell.endswith("w")
        root = f"{w}/run"
        shutil.rmtree(root, ignore_errors=True)
        subprocess.run(["cp", "-a", "--reflink=auto", base, root], check=True)
        os.makedirs(f"{root}/archive")
        os.sync()
        seen = []
        for _ in range(3):
            time.sleep(a.rest)
            seen.append(probe(a, w))
            if seen[-1] >= 0.9 * out["rested_syncs_per_s"]:
                break
        p, _ = s0.start(a.server, conf(root, a.port, f"{root}/archive", arm,
                                       "ash_interval_ms = 100\n" if last else ""), a.port)
        load, m0, t0, cpu = open("/proc/loadavg").read().strip(), s0.meta(a.port), time.monotonic(), cpu_ns(p.pid)
        subprocess.run(["taskset", "-c", "8-11", a.driver, "run", "--engine", "kds", "--conn", conn,
                        "--warehouses", "1", "--terminals", "16", "--rampup", "10", "--measure", str(a.measure),
                        "--seed", str(a.seed + r), "--templates", "only-dlw", "--out", f"{w}/driver.json"], check=True,
                       stdout=subprocess.DEVNULL)
        cpu, m1, d = cpu_ns(p.pid) - cpu, s0.meta(a.port), json.load(open(f"{w}/driver.json"))
        tps = d["throughput"]["tpm"] / 60
        row = {"cell": r, "sampled": last, "seal_s": arm, "probes": seen, "loadavg": load, "tps": tps, "failed": d["failed"],
               "nopm": d["throughput"]["nopm"], "cpu_us_op": cpu / 1e3 / (tps * (a.measure + 10)),
               "meta": [{k: m.get(k) for k in META} for m in (m0, m1)],
               "tx": {t: {"n": v["commits"], "p50_ms": v["p50_ms"], "p99_ms": v["p99_ms"]}
                      for t, v in d["tx"].items()}}
        if last:
            since = int((t0 + 10) * 1e6)
            ash = fetch(a.port, "SELECT sample_ts_us, core, state, event, class FROM sys.ash")
            ash = [x for x in ash if int(x[0]) >= since]
            row["ash"] = collections.Counter("/".join(map(str, x[2:])) for x in ash).most_common(14)
            row["ash_by_core"] = collections.Counter(f"{x[1]}/{x[4]}" for x in ash).most_common(40)
            row["waits"] = fetch(a.port, "SELECT event, class, count, total_us FROM sys.wait_stats WHERE core IS NULL")
        out["c02"].append(row)
        print({k: row[k] for k in ("cell", "seal_s", "tps", "probes")}, row["meta"][1]["wal_archive_age_seals"],
              flush=True)
        json.dump(out, open(a.out, "w"), indent=1)
        stop(p)
        shutil.rmtree(root)


def report(paths):
    rows = [r for path in paths for r in json.load(open(path))["c02"]]
    for arm in (0, 60, 1):
        mine = [r for r in rows if r["seal_s"] == arm]
        delta = lambda r, k: int(r["meta"][1][k]) - int(r["meta"][0][k])
        print(f"seal {arm} s: tps", [round(r["tps"]) for r in mine], "cpu us/op", [round(r["cpu_us_op"]) for r in mine],
              "rolls", [delta(r, "wal_rolls") for r in mine], "age seals", [delta(r, "wal_archive_age_seals") for r in mine],
              "lag", [r["meta"][1]["wal_archive_lag_segments"] for r in mine], "max hold us",
              [r["meta"][1]["wal_roll_hold_max_us"] for r in mine], "failed", [r["failed"] for r in mine])
        for t in mine[0]["tx"] if mine else ():
            print(f"   {t:13s} p50 ms", [r["tx"][t]["p50_ms"] for r in mine], "p99 ms", [r["tx"][t]["p99_ms"] for r in mine])
        for r in mine:
            if "ash" in r:
                print("   ash", r["ash"][:8])


def main():
    ap = argparse.ArgumentParser()
    for x in ("server", "driver", "probe", "work", "out", "only"):
        ap.add_argument("--" + x)
    ap.add_argument("--report", nargs="+")
    ap.add_argument("--cells", default="0,60,1,60w,0w,1w")
    for x, d in (("port", 0), ("seed", 2), ("measure", 45), ("rest", 90)):
        ap.add_argument("--" + x, type=int, default=d)
    a = ap.parse_args()
    if a.report:
        return report(a.report)
    w = os.path.abspath(a.work)
    shutil.rmtree(w, ignore_errors=True)
    os.makedirs(w)
    out = {"quiet": [], "c02": []}
    {"quiet": quiet, "c02": c02}[a.only](a, w, out)
    json.dump(out, open(a.out, "w"), indent=1)


if __name__ == "__main__":
    main()
