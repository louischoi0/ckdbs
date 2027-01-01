#!/usr/bin/env python3
"""IO-AE-001-S6's gate: what `WARM` as an option costs C01 and C02 (H7), and what asks for keys nobody uses cost them (H4).

Two engines of one volume format, the arms of a round rotated:

    A, A2   the opening commit, twice: the noise floor
    B       the closing engine as it comes, `warm_keys_per_second` unset: nobody sends a WARM (H7)
    P       the closing engine at the key's widest, 1,000, beside one session that asks for 8 keys 255 times a second, the
            pace IO-AE-001-S1 and S4 read a writer of 8 keys at (H4)
    F       the same, 64 keys every 2 ms: 32,000 a second asked, about what B-thread's four threads read (31,000,
            IO-AA-001-S1), of which the key lets 1,000 through (H4)

The asked keys are of a table no transaction reads, each on a page asked for once a cell and never in the pool: a cell
serves a reflinked copy of the volume, whose pages no cache holds. C01 and C02 are the archive's, cut to 2 s of ramp-up
and `--measure` seconds, `cores = 4`, templates `mixed`, the log on tmpfs (`DEV-TMPFS`) and the data file on `--workdir`'s disk.
The last round is read under ASH at 10 Hz and is reported apart, never averaged in.

    io_ae_001_close.py --a BIN --b BIN --oltpc BIN --workdir D --out F.json [--rounds 5] [--scenarios C01,C02] [--arms ...]
    io_ae_001_close.py --report F.json
"""
import argparse
import json
import multiprocessing
import os
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import key_ab_001_close as close  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

ARMS = ("A", "A2", "B", "P", "F")
ASKS = {"P": (8, 1 / 255), "F": (64, 0.002)}  # keys an ask, seconds between asks
SCENARIOS = {"C01": 10, "C02": 1}
STRIDE = 104_729  # a prime: neighbours in the order asked are nowhere near on the disk


def volume(args, scenario):
    """The scenario's volume, loaded by the opening engine, with the table nobody reads behind it."""
    base = f"{args.workdir}/{scenario}"
    if os.path.exists(base + ".done"):
        return base
    s = s1.Server(args.a, None, base, 4, 262144, new=False)
    try:
        subprocess.run([args.oltpc, "load", "--engine", "kds", "--conn", f"127.0.0.1:{s1.PORT}", "--warehouses",
                        str(SCENARIOS[scenario]), "--threads", "4", "--seed", "1", "--out", f"{args.workdir}/load.json"],
                       check=True, stdout=subprocess.DEVNULL)
        s.conn.execute("CREATE TABLE aside (id int64 PRIMARY KEY, pad varchar(3800)) BTREE")
        pad = "p" * 3700
        for at in range(1, 2 * args.pages + 1, 100):  # two rows a page
            s.conn.execute("INSERT INTO aside VALUES " + ",".join(f"({k}, '{pad}')" for k in range(at, at + 100)))
    finally:
        s.stop(keep=True)
    open(base + ".done", "w").close()
    return base


def asker(arm, pages, gate, stop, pipe):
    os.sched_setaffinity(0, {8})
    keys, pace = ASKS[arm]
    conn, lats, asked, late = s1.Client(s1.PORT), [], 0, 0
    gate.wait()
    due = time.perf_counter()
    while not stop.is_set():
        now = time.perf_counter()
        if now < due:
            time.sleep(due - now)
        elif now > due + pace:
            late += 1
            due = now
        ids = ", ".join(str(2 * ((asked + i) * STRIDE % pages) + 1) for i in range(keys))
        at = time.perf_counter()
        conn.execute(f"WARM aside WHERE id IN ({ids})")
        lats.append(time.perf_counter() - at)
        asked += keys
        due += pace
    pipe.send({"asked": asked, "asks": len(lats), "late": late, "lat": s1.dist(lats)})
    conn.close()


def warm_meta(conn):
    return {str(r[0]): int(r[1]) for r in fetch(conn, "SELECT field, value FROM sys.meta WHERE section = 'warm'")}


def cell(args, base, scenario, arm, r, out):
    was, sampled = s1.host(), r == args.rounds
    extra = s1.C02 + ("warm_keys_per_second = 1000\n" if arm in ASKS else "")
    s = s1.Server(args.a if arm in ("A", "A2") else args.b, base, f"{args.workdir}/run", 4, 262144, extra, new=False)
    try:
        before = close.sampled(s.conn) if sampled else None
        ctx = multiprocessing.get_context("fork")
        here, there = ctx.Pipe(False)
        gate, stop, kid = ctx.Barrier(2), ctx.Event(), None
        if arm in ASKS:
            kid = ctx.Process(target=asker, args=(arm, args.pages, gate, stop, there), daemon=True)
            kid.start()
            gate.wait(60)
        cpu = dk_close.cpu_ns(s.proc.pid)
        subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn", f"127.0.0.1:{s1.PORT}",
                        "--warehouses", str(SCENARIOS[scenario]), "--terminals", "16", "--rampup", "2", "--measure",
                        str(args.measure), "--seed", str(r + 1), "--templates", "mixed", "--out",
                        f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
        cpu, d = dk_close.cpu_ns(s.proc.pid) - cpu, json.load(open(f"{args.workdir}/run.json"))
        asks = None
        if kid:
            stop.set()
            asks = here.recv()
            kid.join()
        tps = d["throughput"]["tpm"] / 60
        row = {"part": "oltpc", "round": r, "sampled": sampled, "config": scenario, "arm": arm, "host": was, "tps": tps,
               "failed": d["failed"], "cpu_us_op": cpu / 1e3 / (tps * (args.measure + 2)), "asks": asks,
               "lat": {t: {"n": v["commits"], "p50": v["p50_ms"] * 1e3, "p99": v["p99_ms"] * 1e3} for t, v in d["tx"].items()}}
        if arm not in ("A", "A2"):
            row["warm"] = warm_meta(s.conn)
        out.append(row)
        if sampled:
            out.append({"part": "waits", "arm": arm, "config": scenario, "ops": tps * (args.measure + 2),
                        **close.sampled(s.conn, before)})
    finally:
        s.proc.kill()  # the copy is thrown away: no last checkpoint is waited for
        s.stop()
    close.save(args, out)


def report(path):
    rows = json.load(open(path))
    for config in dict.fromkeys(r["config"] for r in rows):
        mine = [r for r in rows if r["config"] == config and r["part"] == "oltpc"]
        timed = [r for r in mine if not r["sampled"]]
        base = [r for r in timed if r["arm"] in ("A", "A2")]
        print(f"\n== {config}: {len(base)} loads of the opening engine, failed {sum(r['failed'] for r in mine)}; the sampled round's tps "
              + " ".join(f"{r['arm']} {r['tps']:,.0f}" for r in mine if r["sampled"]))
        measures = {"tps": lambda r: r["tps"]}
        for kind in base[0]["lat"]:
            if kind.lower() != "delivery":  # a deferred queue's own time
                for p in ("p50", "p99"):
                    measures[f"{kind} {p} us"] = lambda r, kind=kind, p=p: r["lat"][kind][p]
        measures["(cpu us a tx)"] = lambda r: r["cpu_us_op"]
        for name, f in measures.items():
            x, up = [f(r) for r in base], name == "tps"
            print(f"  {name:22} A, A2 {statistics.median(x):9,.1f} ({min(x):,.1f} to {max(x):,.1f})", end="")
            for arm in ("B", "P", "F"):
                y = [f(r) for r in timed if r["arm"] == arm]
                if not y:
                    continue
                m, p = statistics.median(y), close.worse(x, y, up)
                out = m < min(x) if up else m > max(x)
                red = "" if name.startswith("(") else " RED" if out and p < 0.05 else " out" if out else ""
                print(f" | {arm} {m:9,.1f} {100 * (m / statistics.median(x) - 1):+6.2f} % p {p:.3f}{red}", end="")
            print()
        for r in mine:
            if r["asks"]:
                w = r["warm"]
                print(f"  asks {r['arm']} round {r['round']}: {r['asks']['asks']:,} asks, {r['asks']['late']} late, reply p50 "
                      f"{r['asks']['lat']['p50']} us p99 {r['asks']['lat']['p99']}; " + " ".join(
                          f"{k[5:]}={v:,}" for k, v in w.items() if v and k != "warm_keys_per_second"))
    for r in rows:
        if r["part"] == "waits":
            print("\nwaits", r["config"], r["arm"], "samples", r["samples"],
                  [(e, round(100 * n / r["samples"], 1)) for e, n in list(r["ash"].items())[:6]])
            print("  ", sorted(((k, *v) for k, v in r["waits"].items()), key=lambda x: -x[2])[:8])


def main():
    p = argparse.ArgumentParser()
    for a in ("a", "b", "oltpc", "workdir", "out", "report"):
        p.add_argument("--" + a)
    for a, d in (("rounds", 5), ("measure", 10), ("pages", 300_000)):
        p.add_argument("--" + a, type=int, default=d)
    p.add_argument("--scenarios", default="C01,C02")
    p.add_argument("--arms", default=",".join(ARMS))
    p.add_argument("--sampled", default=",".join(ARMS), help="the arms of the sampled round")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    out, arms = [], args.arms.split(",")
    bases = {c: volume(args, c) for c in args.scenarios.split(",")}
    for r in range(args.rounds + 1):
        for c, base in bases.items():
            for i in range(len(arms)):
                arm = arms[(i + r) % len(arms)]
                if r < args.rounds or arm in args.sampled.split(","):
                    cell(args, base, c, arm, r, out)


if __name__ == "__main__":
    main()
