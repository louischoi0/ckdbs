#!/usr/bin/env python3
"""IO-AF-001-S2's to S4's cells: an index step's window (`read_ahead_pages`) over the rig
S0 loaded (`io_af_s0_premise.py`, whose shapes, client and page-cache rule these are).

`instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md` §6 (S2 to S4).

An arm is a mount: `off`, or a hand-on and a width - `k8` asks the kernel
(`WILLNEED`), `t8` the disk queue's four threads, `r8` its ring with a submission of
its own - and a trailing `y` gives the core back once after the first hand-on (Q6 (b)).
`o` is another binary (`--bin-open`), the opening commit's; `offr` is off on the ring.

Parts (`--parts`), each arm once a round, the arms' order shuffled:

    sweep   closed, cold: the statement's own figures, every arm
    beside  open, cold: `hot` never-miss sessions, then `park` sessions whose cold
            keyed reads leave the core by the disk queue (H6)
    held    closed, nothing cold: the pool holds the relation (`pool`), or the page
            cache does (`warm`), against the opening binary (H4)
    landed, landed-held   the two above for the build that landed
    keys, keys-held   S3's: a key set's window and a write's locate, cold beside `hot`
            sessions and alone, and with nothing cold.
    write-held  the last one's `UPDATE` alone, for more statements a slice
    close, close-park, close-held   S4's: four widths beside `hot` sessions (H5), 32 pages beside
            `park` ones (H6), and nothing cold over S2's and S3's reads (Q5)
    keys-gives  S3's sweep, `keys` with two arms more: a trailing `g` is the write that
            gives its core back at its window's first asks, on the binary of 9fca42eaf
            alone: any other runs it as the arm without the `g`, and says nothing

`sweep`, `beside` and `held` need the binary of 203fa23d9, the one commit with
`read_ahead_form`; any other refuses the key.

    tools/io_af_s2_window.py --bin B --bin-open O --port P --out <dir>
"""

import argparse
import json
import os
import random
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import io_af_s0_premise as s0  # noqa: E402
from bb_overhead_benchmark import host_state, meta_all  # noqa: E402
from bl_mixed import must, pct  # noqa: E402
from dt_s0_premise import drop_cache, probe_device, query, start_server, stop_server, warm_cache  # noqa: E402
from io_ae_s1_ceiling import ash_since, deltas, snapshot  # noqa: E402

SHAPES = "b:s8 b:s64 b:s512 b:c8 b:c64 b:c512 h:s64 h:c64".split()
BESIDE = "b:s8 b:s64 b:s512 b:c64 h:s64".split()
PARTS = {
    "sweep": ["off"] + [f"{h}{w}" for h in "ktr" for w in (4, 8, 16, 32)] + ["k8y", "t8y", "r8y"],
    "beside": ["off", "offr", "k8", "t8", "r8", "k8y", "t8y", "r8y"],
    "held": ["o", "off", "k8"],
    # The landed build: the kernel's hand-on with Q6 (b), no form to name.
    "landed": ["off", "w8", "w16", "w32"],
    "landed-held": ["o", "off", "w32"],
    "keys": ["off", "w8", "w32"],
    "keys-gives": ["off", "w8", "w32", "w8g", "w32g"],
    "keys-held": ["o", "off", "w32"],
    "write-held": ["o", "off", "w16", "w32"],
    "close": ["off", "w4", "w8", "w16", "w32"],
    "close-park": ["off", "w32"],
    "close-held": ["o", "off", "w32"],
}
# S3's slices; the write last and open only, what it leaves written back (S0's rule).
KEYS = [("b:in8", "closed"), ("b:in64", "closed"), ("b:in8", "hot"), ("b:in64", "hot"), ("b:up64", "hot")]
CLOSE = [(s, "hot") for s in BESIDE + ["b:c512", "b:in8", "b:in64", "b:up64"]]
CLOSE_PARK = [(s, "park") for s in ("b:s8", "b:s64", "b:c64", "h:s64", "b:in64")]
KEYS_HELD = [("b:s64", "closed"), ("b:in8", "closed"), ("b:in64", "closed"), ("b:up64", "hot")]


def conf_of(arm):
    if arm == "o":  # the opening binary may refuse the key
        return ""
    if arm in ("off", "offr"):  # named: the key's default is 16 since S4
        return "read_ahead_pages = 0\n" + ("disk_queue = ring\n" if arm == "offr" else "")
    if arm[0] == "w":
        return f"read_ahead_pages = {arm[1:].rstrip('g')}\n"
    hand, width, y = re.fullmatch(r"([ktr])(\d+)(y?)", arm).groups()
    form = ("kernel" if hand == "k" else "queue") + ("-yield" if y else "")
    return (f"read_ahead_pages = {width}\nread_ahead_form = {form}\n" +
            ("disk_queue = ring\n" if hand == "r" else ""))


def run_mount(args, rnd, part, arm, cell, read_s, results):
    if cell == "cold":
        drop_cache(args.data)
    else:  # one pass after a cold mount left pages out, in the first run's warm cells
        while warm_cache(args.data) < 0.9999:
            pass
    args.extra_conf = conf_of(arm)
    os.environ.pop("KDS_WIP_WRITE_GIVES", None)
    if arm.endswith("g"):
        os.environ["KDS_WIP_WRITE_GIVES"] = "1"
    binary, args.bin = args.bin, args.bin_open if arm == "o" else args.bin
    proc, err, ctl, pid, _ = start_server(
        args, args.workdir, f"{part}-{arm}-{cell}", 1,
        args.frames_all if cell == "pool" else args.frames, False)
    args.bin = binary
    clients = []
    slices = ([(s, m) for s in BESIDE for m in ("hot", "park")] if part == "beside" else
              [(s, "hot") for s in BESIDE] if part == "landed" else
              list(KEYS) if part in ("keys", "keys-gives") else list(KEYS_HELD) if part == "keys-held" else
              KEYS_HELD[-1:] if part == "write-held" else
              list(CLOSE) if part == "close" else list(CLOSE_PARK) if part == "close-park" else
              [(s, "closed") for s in SHAPES + ["b:in8", "b:in64"]] if part == "close-held" else
              [(s, "closed") for s in SHAPES])
    shapes = list(dict.fromkeys(s for s, _m in slices))
    try:
        for t in ("af_b", "af_h", "af_hot"):
            query(ctl, f"SELECT id FROM {t} WHERE id = 1")
            if cell == "pool" or t == "af_hot":
                query(ctl, f"SELECT COUNT(id) FROM {t} WHERE c0 = -1")
        roles = [("stmt", 0)] + ([("hot", 0), ("hot", 1), ("park", 0), ("park", 1)]
                                 if part in ("beside", "landed", "close-park") else
                                 [("hot", 0), ("hot", 1)] if part.startswith(("keys", "write")) or part == "close" else [])
        for n, (role, index) in enumerate(roles):
            clients.append((role, subprocess.Popen(
                ["taskset", "-c", args.client_cpus.split(",")[n], sys.executable, s0.__file__,
                 "--client", "--role", role, "--index", str(index), "--port", str(args.port),
                 "--rows", str(args.rows), "--data", args.data, "--shapes", ",".join(shapes),
                 "--pages", os.path.join(args.workdir, "pages.json"), "--hot", "2",
                 "--hot-rate", "500" if role == "hot" else "150"],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)))
        for role, p in clients:
            if p.stdout.readline() != "ready\n":
                raise SystemExit(f"{role} did not connect")
        last = rnd == args.rounds
        if last:
            must(ctl, "SET ASH INTERVAL_MS 100")
        random.Random(f"{rnd}:{part}").shuffle(slices)  # one order for every arm of a round
        slices.sort(key=lambda x: ":up" in x[0])
        if cell == "pool":  # the indexes' leaves read once
            for s in shapes:
                rng, shape = random.Random(1), s0.Shape(s, args, s0.scattered(args.rows))
                for _ in range(20 if ":up" not in s else 0):
                    must(ctl, shape.draw(rng)[0])
        for s, mode in slices:
            n = int(re.search(r"\d+$", s).group())
            plan = {"cell": cell, "shape": s, "seed": f"{rnd}:{s}:{mode}",
                    "seconds": args.seconds if mode == "closed" else args.open_seconds,
                    "interval": 0 if mode == "closed" else max(0.004, n * read_s / 0.25),
                    "start": time.time() + 0.05}
            idle = dict(plan, seconds=0)
            before, ash_from = snapshot(ctl, pid), time.clock_gettime_ns(time.CLOCK_MONOTONIC) // 1000
            meta = meta_all(ctl.conn)
            for role, p in clients:
                p.stdin.write(json.dumps(plan if role in ("stmt", mode) else idle) + "\n")
                p.stdin.flush()
            outs = [(role, json.loads(p.stdout.readline())) for role, p in clients]
            after = meta_all(ctl.conn)
            d = deltas(before, snapshot(ctl, pid))
            stmt = outs[0][1]
            ran = sum(stmt["lat"])
            reads = d["waits"].get("io.page_read", {})
            row = {"round": rnd, "part": part, "arm": arm, "cell": cell, "shape": s, "mode": mode,
                   "statements": len(stmt["lat"]), "stmt": pct(stmt["lat"]),
                   "per_s": round(len(stmt["lat"]) / max(ran, 1e-9), 1),
                   "beside": pct([x for r, o in outs if r == mode for x in o["late"]]),
                   "beside_own": pct([x for r, o in outs if r == mode for x in o["lat"]]),
                   "reads": reads.get("count", 0), "read_us": reads.get("total_us", 0),
                   "read_share": round(reads.get("total_us", 0) / max(ran * 1e6, 1), 3),
                   "asked": int(after.get("read_ahead_asked", 0)) - int(meta.get("read_ahead_asked", 0)),
                   "refused": int(after.get("read_ahead_refused", 0)) - int(meta.get("read_ahead_refused", 0)),
                   "parks": d["meta"]["contention_miss_reruns"],
                   "unsent": sum(o["unsent"] for _r, o in outs),
                   "errors": sum(o["errors"] for _r, o in outs), "wrong": sum(o["wrong"] for _r, o in outs),
                   "first_error": next((o["first_error"] for _r, o in outs if o["first_error"]), None),
                   "loadavg": os.getloadavg()[0], **d}
            if last:
                row["ash"] = ash_since(ctl, ash_from)
            results.append(row)
            with open(os.path.join(args.out, "slices.jsonl"), "a") as f:
                f.write(json.dumps(row) + "\n")
            print(f"r{rnd} {part:<6} {arm:<4} {cell:<4} {s:<7} {mode:<6} n={row['statements']:<6} "
                  f"p50={row['stmt'].get('p50_us')} p99={row['stmt'].get('p99_us')} "
                  f"beside p50={row['beside'].get('p50_us')} p99={row['beside'].get('p99_us')} "
                  f"share={row['read_share']} asked={row['asked']} refused={row['refused']} "
                  f"err={row['errors']} wrong={row['wrong']}", flush=True)
            if ":up" in s:
                must(ctl, "SYNC")
    finally:
        for _role, p in clients:
            p.stdin.close()
            p.wait(20)
        stop_server(proc, err)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bin", required=True)
    p.add_argument("--bin-open", required=True)
    p.add_argument("--port", type=int, required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--workdir", default=os.path.expanduser("~/bench-runs/io-af-001/s0"))
    p.add_argument("--parts", default="sweep,beside,held")
    p.add_argument("--arms", help="only these, comma-separated")
    p.add_argument("--cells", default="pool,warm", help="of the held parts")
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--seconds", type=float, default=0.6)
    p.add_argument("--open-seconds", type=float, default=1.2)
    p.add_argument("--rows", type=int, default=114_688)
    p.add_argument("--outer-groups", type=int, default=400)
    p.add_argument("--frames", type=int, default=4096)
    p.add_argument("--frames-all", type=int, default=57344)
    p.add_argument("--server-cpu", default="1")
    p.add_argument("--client-cpus", default="4,5,6,7,3")
    args = p.parse_args()
    os.environ.setdefault("KDS_CLIENT_TIMEOUT", "120")
    args.data = os.path.join(args.workdir, "af.db")
    os.makedirs(args.out, exist_ok=True)
    open(os.path.join(args.out, "slices.jsonl"), "w").close()
    t0, before, results = time.time(), host_state(), []
    probes = [probe_device(args.data, 4000, 1)]
    for rnd in range(1, args.rounds + 1):
        for part in args.parts.split(","):
            mounts = [(a, c) for c in (args.cells.split(",") if part.endswith("held") else ("cold",))
                      for a in PARTS[part] if not args.arms or a in args.arms.split(",")]
            random.Random(f"{rnd}:{part}:mounts").shuffle(mounts)
            for arm, cell in mounts:
                run_mount(args, rnd, part, arm, cell, probes[0]["p50_us"] / 1e6, results)
        probes.append(probe_device(args.data, 4000, rnd + 1))
    args.extra_conf = ""
    with open(os.path.join(args.out, "run.json"), "w") as f:
        json.dump({"args": vars(args), "probes": probes, "host_before": before,
                   "host_after": host_state(), "wall_s": round(time.time() - t0, 1)}, f, indent=1)


if __name__ == "__main__":
    main()
