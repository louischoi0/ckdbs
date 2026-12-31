#!/usr/bin/env python3
"""PLAN-AE-002-S5, the close: the whole milestone against the engine without it.

Built on `plan_ae_002_s1.py`, whose arms, cells and tmpfs log (`DEV-TMPFS`) it keeps:

    light    `past-4c` light alone, `--rounds` rounds of base, base, manual, auto,
             endless: the two readings S1 left unrepeated, with an A/A beside them
    oltpc    the archive's four scenarios cut to size: C01 (10 warehouses, 16
             terminals), C02 (1, 16), C03 (10, 16, a pool `--c03-frames` large) and
             C04 (10, 1), 2 s of ramp-up and 10 s measured
    stops    the mount's and the clean stop's time: `base`, `manual` with no
             statistic, `auto` with the workload's, and `full`, a store at its
             ceiling, with `base-full`, that volume under `base`, over the volumes of `oltpc` and `prep`

In `oltpc` and `stops` the arm `auto` starts from a volume on which the engine had
already gathered, stopped cleanly: its statistics are published when the run begins,
which is the state an instance is in by default. `prep` makes the volumes.

    plan_ae_002_s5.py --base BIN --new BIN --oltpc BIN --workdir D --out F.json
                      --only prep|light|oltpc|stops [--rounds N] | --report F.json
"""
import argparse
import collections
import json
import os
import random
import shutil
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

FRAMES = 262144
SCENARIOS = {"C01": (10, 16, FRAMES), "C02": (1, 16, FRAMES), "C03": (10, 16, 0), "C04": (10, 1, FRAMES)}


def volume(args, warehouses, arm):
    return f"{args.workdir}/w{warehouses}" + ("-stats" if arm == "auto" else "")


def start(args, arm, base, frames, extra=s1.C02, cores=4):
    return s1.Server(args.base if arm == "base" else args.new, base, args.run_dir or f"{args.workdir}/run", cores, frames, extra,
                     new=arm != "base", update="auto" if arm == "auto" else "manual")


def published(conn):
    return len(fetch(conn, "SELECT name FROM sys.column_statistics WHERE state = 'published'"))


def again(args, base):
    """Mounted and stopped once more, as the volume with statistics is: the mount recycles the load's log."""
    s = start(args, "base", base, FRAMES)
    time.sleep(10)
    s.conn.close()
    s.proc.terminate()
    s.proc.wait(120)
    shutil.rmtree(base)
    shutil.move(s.dir, base)
    shutil.move(s1.WAL, f"{base}/wal")


def prep(args, out):
    for w in (1, 10):
        base = volume(args, w, "base")
        if not os.path.exists(base + ".done"):
            s = s1.Server(args.base, None, base, 4, FRAMES, s1.C02, new=False)
            subprocess.run([args.oltpc, "load", "--engine", "kds", "--conn", f"127.0.0.1:{s1.PORT}", "--warehouses",
                            str(w), "--threads", "4", "--seed", "1", "--out", f"{args.workdir}/load.json"],
                           check=True, stdout=subprocess.DEVNULL)
            s.stop(keep=True)
            again(args, base)
            open(base + ".done", "w").close()
        to = volume(args, w, "auto")
        if not os.path.exists(to + ".done"):
            s = start(args, "auto", base, FRAMES)
            quiet = 0
            while quiet < 6:  # no gather running, waiting or newly finished for 6 s
                was = s1.gathers(s.conn)
                time.sleep(1)
                now = s1.gathers(s.conn)
                quiet = quiet + 1 if now.get("gather_steps") == was.get("gather_steps") else 0
            shown = [list(map(str, r)) for r in
                     fetch(s.conn, "SELECT name, state, leaves_read, steps, detail FROM sys.statistics_gathers")]
            out.append({"part": "prep", "config": f"w{w}", "arm": "auto", "kind": "prep", "gathers": shown,
                        "published": published(s.conn), "counters": now})
            s1.save(args, out)
            s.conn.close()
            s.proc.terminate()
            s.proc.wait(120)
            shutil.rmtree(to, ignore_errors=True)
            shutil.move(s.dir, to)
            shutil.move(s1.WAL, f"{to}/wal")
            open(to + ".done", "w").close()
    full = f"{args.workdir}/full"
    if not os.path.exists(full + ".done"):
        s = s1.Server(args.new, None, full, 1, 65536)
        docs, n, columns = 0, 0, 40
        text = "%64".join(["v"] * 3)
        while True:  # versions of one long document, until the store refuses one
            t = f"f{n}"
            s.conn.execute(f"CREATE TABLE {t} (id int64 PRIMARY KEY, "
                           + ", ".join(f"c{i} varchar(200)" for i in range(columns)) + ") BTREE")
            try:
                for i in range(columns):
                    values = ",".join(f"{chr(97 + v // 26)}{chr(97 + v % 26)}{text * 20}=10" for v in range(100))
                    doc = (f"KDS-STATISTICS 1 COLUMN type=varchar(200) rows=1000000 distinct=100000 leaves=1000 "
                           f"leaves_read=200 rows_read=20000 nulls=0 spilled=0 common={values}")
                    for _ in range(9):
                        s.conn.execute(f"IMPORT STATISTICS ON {t} (c{i}) FROM '{doc}'")
                        docs += 1
            except Exception as e:  # noqa: BLE001 - the ceiling's refusal, recorded
                out.append({"part": "prep", "config": "full", "arm": "manual", "kind": "prep", "versions": docs,
                            "refused": str(e)[:300], "counters": s1.gathers(s.conn)})
                s1.save(args, out)
                break
            n += 1
        s.stop(keep=True)
        open(full + ".done", "w").close()


def light(args, out):
    base = f"{args.workdir}/base-points"
    s1.load(args, base, args.rows)
    arms = args.arms.split(",")
    for r in range(args.rounds):
        # Rounds of another step give other neighbours; an even count of arms has no step of 2.
        turn, step = r % len(arms), 2 if r >= len(arms) and len(arms) % 2 else 1
        places = [(turn + i * step) % len(arms) for i in range(len(arms))]
        if args.shuffle:
            random.Random(args.shuffle * 1000 + r).shuffle(places)
        for at in places:
            arm = arms[at]
            was = s1.host()
            s = start(args, arm, base, 4096, extra="")
            res = s1.cell(s, arm, args.kind, 4, args.rows, args.cell_s, r == args.rounds - 1)
            name = arm if arms.index(arm) == at else arm + "2"
            out.append({"part": "light", "round": r, "config": "past-4c", "arm": name, "kind": args.kind, "host": was, **res})
            s1.save(args, out)
            s.stop()


def oltpc(args, out):
    arms = args.arms.split(",")
    for r in range(args.rounds):
        for name in args.scenarios.split(","):
            w, terminals, frames = SCENARIOS[name]
            for arm in arms[r % len(arms):] + arms[:r % len(arms)]:
                was = s1.host()
                s = start(args, arm, volume(args, w, args.volume or arm), frames or args.c03_frames)
                sampled = r == args.rounds - 1
                if sampled:
                    s.conn.execute("SET ASH INTERVAL_MS 100")
                before = s1.gathers(s.conn) if arm != "base" else {}
                stats = published(s.conn) if arm != "base" else 0
                waits, cpu, io = s1.waits(s.conn), dk_close.cpu_ns(s.proc.pid), s1.io_of(s.proc.pid)
                subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn",
                                f"127.0.0.1:{s1.PORT}", "--warehouses", str(w), "--terminals", str(terminals),
                                "--rampup", "2", "--measure", str(args.measure), "--seed", str(r + 1), "--templates",
                                "mixed", "--out", f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
                d = json.load(open(f"{args.workdir}/run.json"))
                io2 = s1.io_of(s.proc.pid)
                cpu = dk_close.cpu_ns(s.proc.pid) - cpu
                tps = d["throughput"]["tpm"] / 60
                row = {"part": "oltpc", "round": r, "config": name, "arm": arm, "kind": "mix", "host": was, "tps": tps,
                       "nopm": d["throughput"]["nopm"], "failed": d["failed"], "statistics": stats,
                       "cpu_us_op": cpu / 1e3 / (tps * (args.measure + 2)),
                       "read_mb": (io2["read_bytes"] - io["read_bytes"]) / 1e6,
                       "write_mb": (io2["write_bytes"] - io["write_bytes"]) / 1e6,
                       "lat": {t: {"n": v["commits"], **{p: v[f"{p}_ms"] * 1000 for p in ("p50", "p95", "p99", "p999")}}
                               for t, v in d["tx"].items()}}
                if arm != "base":
                    after = s1.gathers(s.conn)
                    row["gather"] = {k: v - before.get(k, 0) if k != "gather_step_us_max" else v
                                     for k, v in after.items()}
                if sampled:
                    now = s1.waits(s.conn)
                    row["waits"] = {"/".join(map(str, k)): [v[0] - waits.get(k, (0, 0))[0], v[1] - waits.get(k, (0, 0))[1]]
                                    for k, v in now.items() if v != waits.get(k)}
                    ash = fetch(s.conn, "SELECT state, event, class FROM sys.ash")
                    row["ash"] = dict(collections.Counter("/".join(map(str, x)) for x in ash).most_common(12))
                out.append(row)
                s1.save(args, out)
                s.stop()


def stops(args, out):
    """A volume stopped cleanly, mounted and stopped again. The copy is outside both times."""
    for r in range(args.rounds):
        cells = [("base", volume(args, 1, "base")), ("manual", volume(args, 1, "base")), ("auto", volume(args, 1, "auto")),
                 ("full", f"{args.workdir}/full"), ("base-full", f"{args.workdir}/full")]
        for name, base in cells[r % 5:] + cells[:r % 5]:
            arm = "base" if name == "base-full" else name  # `full`'s volume, on which `base` finds no store
            s = start(args, arm, base, 65536, extra="")
            conf, binary = f"{s.dir}/kds.conf", args.base if arm == "base" else args.new
            stats = s1.gathers(s.conn).get("column_statistics_bytes") if arm != "base" else 0
            s.conn.close()
            s.proc.terminate()
            s.proc.wait(120)
            at = time.perf_counter()
            s.proc = subprocess.Popen(["taskset", "-c", "0-3", binary, "--config", conf],
                                      stdout=open(f"{s.dir}/out.log", "a"), stderr=subprocess.STDOUT)
            while True:
                try:
                    s.conn = s1.Client(s1.PORT)
                    break
                except OSError:
                    if s.proc.poll() is not None or time.perf_counter() - at > 60:
                        raise SystemExit("the server did not mount again")
                    time.sleep(0.0005)
            mount = time.perf_counter() - at
            held = s1.gathers(s.conn).get("column_statistics_bytes") if arm != "base" else 0
            s.conn.close()
            at = time.perf_counter()
            s.proc.terminate()
            s.proc.wait(120)
            out.append({"part": "stops", "round": r, "config": "stops", "arm": name, "kind": "stops",
                        "mount_ms": mount * 1e3, "stop_ms": (time.perf_counter() - at) * 1e3,
                        "statistics_bytes": [stats, held]})
            s1.save(args, out)
            shutil.rmtree(s.dir, ignore_errors=True)
            shutil.rmtree(s1.WAL, ignore_errors=True)


def report(path):
    rows = json.load(open(path))
    for part in dict.fromkeys(r["part"] for r in rows):
        mine = [r for r in rows if r["part"] == part]
        if part == "prep":
            print(*(json.dumps(r) for r in mine), sep="\n")
            continue
        for config in dict.fromkeys(r["config"] for r in mine):
            here = [r for r in mine if r["config"] == config]
            if part == "stops":
                measures = {k: (lambda r, k=k: r[k]) for k in ("mount_ms", "stop_ms")}
            else:
                measures = {"tps": lambda r: r["tps"], "refused": lambda r: r.get("refused", r.get("failed")),
                            "cpu us/op": lambda r: r["cpu_us_op"]}
                for what in here[0]["lat"]:
                    for p in ("p50", "p99"):
                        measures[f"{what} {p} us"] = lambda r, w=what, p=p: r["lat"][w][p]
            for name, f in measures.items():
                print(f"\n{config} {name}")
                for arm in dict.fromkeys(r["arm"] for r in here):
                    xs = [f(r) for r in here if r["arm"] == arm]
                    print(f"  {arm:8} mean {statistics.mean(xs):12,.1f}  median {statistics.median(xs):12,.1f}  "
                          f"range {min(xs):,.1f} to {max(xs):,.1f}")
        for r in mine:
            if "gather" in r and r["gather"].get("gather_steps"):
                print(r["config"], r["arm"], "round", r["round"], "steps", r["gather"]["gather_steps"])


def main():
    p = argparse.ArgumentParser()
    for a in ("base", "new", "oltpc", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--rows", type=int, default=400_000)
    p.add_argument("--measure", type=int, default=10)
    p.add_argument("--c03-frames", type=int, default=32768)
    p.add_argument("--arms", default="base,manual,auto")
    p.add_argument("--scenarios", default=",".join(SCENARIOS))
    p.add_argument("--volume", help="oltpc: every arm on the volume of this one (`auto`: with statistics)")
    p.add_argument("--run-dir", help="where a cell's copy lives; a tmpfs one takes the drive out of `light` (a diagnostic)")
    p.add_argument("--shuffle", type=int, default=0, help="light: each round's order drawn from this seed")
    p.add_argument("--kind", default="light", help="light: or `updates`, whose sessions update alone")
    p.add_argument("--cell-s", type=int, default=5, help="light: a cell's seconds")
    p.add_argument("--only", default="prep")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    out = []
    {"prep": prep, "light": light, "oltpc": oltpc, "stops": stops}[args.only](args, out)


if __name__ == "__main__":
    main()
