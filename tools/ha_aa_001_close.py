#!/usr/bin/env python3
"""HA-AA-001's close: what the milestone costs a primary under C02, its opening
commit against its closing one, with the archive off and on.

    ha_aa_001_close.py --base BIN --head BIN --driver OLTPC --probe SYNCBENCH --work DIR
                       --port P --out F.json [--measure 45] [--rest 90] [--seed 2]
    ha_aa_001_close.py --report F.json

The cells are S2's (`ha_aa_001_s2.py`: C02, `DEV-GATED`), and the arms of a
round stand beside each other in an order the second round reverses.
`wal_seal_interval_s` is unset in every arm: what it costs is S2's reading. The
second round is read under ASH at 10 Hz.
"""
import argparse, collections, json, os, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ha_aa_001_s0 as s0  # noqa: E402
import ha_aa_001_s2 as s2  # noqa: E402
from dk_close import cpu_ns  # noqa: E402

ARMS = (("base", False), ("head", False), ("head", True), ("base", True))
ROUNDS = (ARMS, (ARMS[1], ARMS[0], ARMS[3], ARMS[2]))


def cell(a, w, base, arm, archived, sampled, seed, rested):
    root = f"{w}/run"
    shutil.rmtree(root, ignore_errors=True)
    subprocess.run(["cp", "-a", "--reflink=auto", base, root], check=True)
    os.makedirs(f"{root}/archive")
    os.sync()
    seen = []
    for _ in range(3):
        time.sleep(a.rest)
        seen.append(s2.probe(a, w))
        if seen[-1] >= 0.9 * rested:
            break
    binary = {"base": a.base, "head": a.head}[arm]
    cfg = s2.conf(root, a.port, f"{root}/archive" if archived else None, 0,
                  "ash_interval_ms = 100\n" if sampled else "")
    p, _ = s0.start(binary, cfg, a.port)
    try:
        row = read(a, w, p, sampled, seed)
    finally:
        s2.stop(p)
    shutil.rmtree(root)
    return {"arm": arm, "archive": archived, "sampled": sampled, "probes": seen,
            "gated": seen[-1] >= 0.9 * rested, **row}


def read(a, w, p, sampled, seed):
    load, m0, t0, cpu = open("/proc/loadavg").read().strip(), s0.meta(a.port), time.monotonic(), cpu_ns(p.pid)
    subprocess.run(["taskset", "-c", "8-11", a.driver, "run", "--engine", "kds", "--conn", f"127.0.0.1:{a.port}:2",
                    "--warehouses", "1", "--terminals", "16", "--rampup", "10", "--measure", str(a.measure),
                    "--seed", str(seed), "--templates", "only-dlw", "--out", f"{w}/driver.json"], check=True,
                   stdout=subprocess.DEVNULL)
    cpu, m1, d = cpu_ns(p.pid) - cpu, s0.meta(a.port), json.load(open(f"{w}/driver.json"))
    tps = d["throughput"]["tpm"] / 60
    row = {"loadavg": load, "tps": tps,
           "nopm": d["throughput"]["nopm"], "failed": d["failed"],
           "cpu_us_op": cpu / 1e3 / (tps * (a.measure + 10)),
           "meta": [{k: m.get(k) for k in s2.META} for m in (m0, m1)],
           "tx": {t: {"n": v["commits"], "p50_ms": v["p50_ms"], "p99_ms": v["p99_ms"]} for t, v in d["tx"].items()}}
    if sampled:
        since = int((t0 + 10) * 1e6)
        ash = s2.fetch(a.port, "SELECT sample_ts_us, core, state, event, class FROM sys.ash")
        ash = [x for x in ash if int(x[0]) >= since]
        row["ash_samples"] = len(ash)
        row["ash"] = collections.Counter("/".join(map(str, x[2:])) for x in ash).most_common(14)
        row["waits"] = s2.fetch(a.port, "SELECT event, class, count, total_us FROM sys.wait_stats WHERE core IS NULL")
    return row


def report(path):
    out = json.load(open(path))
    print("rested", round(out["rested_syncs_per_s"]))
    for arm, archived in ARMS:
        mine = [r for r in out["cells"] if (r["arm"], r["archive"]) == (arm, archived)]
        print(f"{arm}, archive {'on' if archived else 'off'}: tps", [round(r["tps"]) for r in mine], "cpu us/op",
              [round(r["cpu_us_op"]) for r in mine], "rolls",
              [int(r["meta"][1]["wal_rolls"]) - int(r["meta"][0]["wal_rolls"]) for r in mine], "failed",
              [r["failed"] for r in mine], "probes", [[round(x) for x in r["probes"]] for r in mine], "load",
              [r["loadavg"].split()[0] for r in mine])
        if not all(r["probes"][-1] >= 0.9 * out["rested_syncs_per_s"] for r in mine):
            print("   A CELL RAN BELOW THE GATE")
        for t in mine[0]["tx"] if mine else ():
            print(f"   {t:13s} p50 ms", [r["tx"][t]["p50_ms"] for r in mine], "p99 ms", [r["tx"][t]["p99_ms"] for r in mine])
        for r in mine:
            if "ash" in r:
                n = r.get("ash_samples", sum(c for _, c in r["ash"]))
                print("   ash", n, [(e, round(100 * c / n, 1)) for e, c in r["ash"][:6]])
                print("   flush wait us", [round(int(x[3]) / int(x[2])) for x in r["waits"] if x[0] == "commit.wal_flush"])


def main():
    ap = argparse.ArgumentParser()
    for x in ("base", "head", "driver", "probe", "work", "out", "report"):
        ap.add_argument("--" + x)
    for x, d in (("port", 0), ("seed", 2), ("measure", 45), ("rest", 90)):
        ap.add_argument("--" + x, type=int, default=d)
    a = ap.parse_args()
    if a.report:
        return report(a.report)
    w = os.path.abspath(a.work)
    shutil.rmtree(w, ignore_errors=True)
    os.makedirs(w)
    # Loaded once by the opening commit: both read it, no format moved.
    base, out = f"{w}/base", {"cells": []}
    p, _ = s0.start(a.base, s2.conf(base, a.port, None, 0), a.port)
    subprocess.run([a.driver, "load", "--engine", "kds", "--conn", f"127.0.0.1:{a.port}:2", "--warehouses", "1",
                    "--threads", "4", "--seed", "1", "--kinds", s0.KINDS, "--out", f"{w}/load.json"], check=True)
    s2.stop(p)
    time.sleep(a.rest)
    out["rested_syncs_per_s"] = s2.probe(a, w)
    for n, order in enumerate(ROUNDS):
        for arm, archived in order:
            row = cell(a, w, base, arm, archived, n == len(ROUNDS) - 1, a.seed + n, out["rested_syncs_per_s"])
            out["cells"].append(row)
            print(time.strftime("%H:%M:%S"), {k: row[k] for k in ("arm", "archive", "tps", "cpu_us_op", "probes")}, flush=True)
            json.dump(out, open(a.out, "w"), indent=1)


if __name__ == "__main__":
    main()
