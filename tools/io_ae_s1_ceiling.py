#!/usr/bin/env python3
"""IO-AE-001-S1's and S4's cells: what a read sent ahead of a write is worth,
by `SELECT` (S1, no build) and by `WARM` (S4). **The W and TW arms need a server
built at `55edb2139`**: the verb was withdrawn at the milestone's close.

`instructions/v3.7.0/workorder-io-ae-001-a-key-warmed-ahead.md` §5 (S1); the
cells' reasons are `io-ae-001-s0-census.md` §9. One btree, `ae_big`, several
times the pool, its cold pages answered by the device: the server runs in a
memory-limited scope, as `tools/dt_s0_premise.py`'s (whose helpers this uses).

Sessions, all connected for a whole mount:

    writer  `UPDATE ae_big SET c0 = c0 + 1 WHERE id IN (<K cold keys>)`,
            one autocommit statement a batch (`id = k` at K = 1)
    askers  the read sent ahead: `SELECT id FROM ae_big WHERE id IN (<keys>)`
            of the writer's coming batch. `--askers` connections share a batch's
            keys: one `SELECT` reads its keys one at a time, and a `WARM` would
            ask for all together (R7)
    hot     point reads of resident keys on the writer's core, open-loop

A mount is one `cores` value; inside it the arms are slices of `--seconds`,
in an order drawn anew each round, so a round is one interleaved pair of
every arm with A. The closed-loop slices come last in a round, each followed by
a `SYNC` and `--settle` seconds: they write as fast as the device takes it.
Slices, for each K of `--sets` (TA and TB: of `--closed-sets`):

    A       open-loop: a batch every `--util`-th of its device time; no ask
    B<g>    A, and the batch's keys asked g device reads before it is due
    O<g>    B<g> by one `SELECT` on one connection: H3's arm (K > 1)
    C<g>    B<g> with half the keys asked wrong (at K = 1, every other ask)
    TA, TB  closed-loop: batches back to back; in TB an asker keeps at most
            `--ahead` batches in front of the writer, and one the writer has
            caught goes on from there (`skipped`): asking for a batch already
            written is no read ahead. Their figure is batches a second; a
            closed writer's latency is its service time, no schedule behind it

S4 adds, by one connection as O is:

    W<g>    B<g>'s keys asked by one `WARM`
    TO, TW  TB with every batch asked by one `SELECT`, by one `WARM`

`--slices` names a round's arms itself, `<arm>[/<option>...]:<K>`, and the
closed ones then run in the order written, reversed every other round, so each
stands before its base as often as after it. Options: `/g` the writer commits
under `group`, waiting for its sync; `/b<n>` and `/u<n>` the hint budget and the
usage a hint's page enters at, which only a server built with S4's probe patch
(`bench/<version>/archive/io-ae-001-s4/probe.patch`) obeys, through `--probe`.

An open session that falls behind is cut at the slice's end, and the batches
due and never sent are its `unsent`: with any, its p99 reads low.

**Above one core the placer moves a session at any statement** (`server/
load_placer.hpp`), so a core cannot be kept by connecting to it. The writer and
the hot sessions declare `analytic`, which holds them on core 0, the one batch
core of four, and every other session off it; `cores_seen` says where each ended.

A device read is the `O_DIRECT` probe's p50, taken before the first mount.
Method `DEV-GATED`: each mount waits `--rest` seconds idle and then for a
probe rate at or above 90 % of the rested one: `--rested-us`, or the first probe's.

Reads made on a core are `io.page_read` + `io.var_heap_read` less the parks: a
park books one `io.page_read` and the copy after it none (DE-R9). A park is
`contention_miss_reruns`, one a discarded run, or `warm_parks`; `pool_would_wait` counts
refusals, and a run may meet several. A read the page cache answered is among
them: `waits` has the time beside the count.

    tools/io_ae_s1_ceiling.py --bin build-release/kds_server --port P \\
        --workdir ~/bench-runs/io-ae-001/s1 --out bench/<version>/archive/<name>
"""

import argparse
import collections
import json
import mmap
import os
import random
import shutil
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bb_overhead_benchmark import host_state, meta_all  # noqa: E402
from ba_census import data_device  # noqa: E402
from bl_mixed import connect_on, must, pct  # noqa: E402
from dt_s0_premise import (cached_fraction, cgroup_dir, drop_cache, probe_device,  # noqa: E402
                           proc_io, query, rss_anon_kb, start_server, stop_server)

TABLE = "ae_big"


def batch_keys(args, seed, i, k):
    """Batch `i` of a slice: K distinct cold keys, the same for both sessions."""
    return random.Random(f"{seed}:{i}").sample(range(args.hot_keys + 1, args.rows + 1), k)


def where(keys):
    return f"id = {keys[0]}" if len(keys) == 1 else f"id IN ({', '.join(map(str, keys))})"


def asked_keys(args, plan, i):
    """What asker `args.index` asks of batch `i`: its share, or the whole."""
    keys = batch_asked(args, plan, i)
    return keys[args.index::args.askers] if plan["split"] else keys


def batch_asked(args, plan, i):
    keys = batch_keys(args, plan["seed"], i, plan["k"])
    if not plan["wrong"]:
        return keys
    other = batch_keys(args, plan["seed"] + ":wrong", i, plan["k"])
    if len(keys) == 1:
        return keys if i % 2 else other
    half = len(keys) // 2
    return keys[:half] + other[half:]


def wait_until(t):
    """Sleeps to within a millisecond of `t`, then spins: a gap is tens of us."""
    left = t - time.time()
    if left > 0.0015:
        time.sleep(left - 0.001)
    while time.time() < t:
        pass


# ---- one session, a slice at a time -----------------------------------------

def client(args):
    be = connect_on(args.port, args.core)
    if args.level:
        must(be, f"SET PRIORITY {args.level}")  # the next statement's head moves it
    with open(args.shared, "r+b") as f:
        shared = mmap.mmap(f.fileno(), 8)  # the writer's current batch, for TB
    print(json.dumps({"core": meta_all(be.conn).get("core")}), flush=True)
    for line in sys.stdin:
        plan = json.loads(line)
        out = {"lat": [], "late": [], "errors": 0, "first_error": None, "wrong_reply": 0,
               "unsent": 0, "skipped": 0}
        role, start, stop = args.role, plan["start"], plan["start"] + plan["seconds"]
        closed = plan["closed"]
        if role == "writer" and plan["group"]:
            must(be, "SET DURABILITY GROUP")
        asks = plan["ask"] and args.index < (min(plan["k"], args.askers) if plan["split"] else 1)
        if role == "asker" and not asks:
            wait_until(stop)
            print(json.dumps(out), flush=True)
            continue
        rng = random.Random(f"{plan['seed']}:{args.index}")
        interval = 1.0 / args.hot_rate if role == "hot" else plan["interval"]
        lead = plan["gap_s"] if role == "asker" and not closed else 0.0
        phase = interval * args.index / max(1, args.hot) if role == "hot" else 0.0
        time.sleep(max(0.0, start - lead - 0.02 - time.time()))
        # A closed asker starts on batch 1: batch 0 is the writer's at once.
        i = 1 if role == "asker" and closed else 0
        while True:
            if role == "asker" and closed:
                while (at := struct.unpack("<q", shared[:8])[0]) + args.ahead < i:
                    if time.time() >= stop:
                        break
                if i <= at:  # the writer is on it, or past it
                    out["skipped"] += at + args.ahead - i
                    i = at + args.ahead
            if role == "hot":
                sql = f"SELECT id, c0 FROM {TABLE} WHERE id = {rng.randint(1, args.hot_keys)}"
            elif role == "writer":
                keys = batch_keys(args, plan["seed"], i, plan["k"])
                sql = f"UPDATE {TABLE} SET c0 = c0 + 1 WHERE {where(keys)}"
            else:
                verb = "WARM" if plan["ask"] == "warm" else "SELECT id FROM"
                sql = f"{verb} {TABLE} WHERE {where(asked_keys(args, plan, i))}"
            if closed and role != "hot":
                if role == "writer":
                    shared[:8] = struct.pack("<q", i)
                due = max(time.time(), start)
            else:
                due = start + phase + i * interval
            if due >= stop or time.time() >= stop:
                break
            wait_until(due - lead)
            t0 = time.time()
            reply, kind, err = be.run(sql)
            t1 = time.time()
            if kind:
                out["errors"] += 1
                out["first_error"] = out["first_error"] or err
            elif role == "writer" and reply != f"UPDATED {plan['k']}":
                out["wrong_reply"] += 1
                out["first_error"] = out["first_error"] or reply[:120]
            out["lat"].append(t1 - t0)
            out["late"].append(t1 - (due - lead))
            i += 1
        out["span_s"] = time.time() - start
        while not (closed and role != "hot") and start + phase + i * interval < stop:
            out["unsent"] += 1
            i += 1
        if role == "writer" and plan["group"]:
            must(be, "SET DURABILITY RELAXED")
        out["core"] = meta_all(be.conn).get("core")
        print(json.dumps(out), flush=True)


# ---- one mount ---------------------------------------------------------------

def snapshot(ctl, pid):
    waits = {r["event"]: (int(r["count"]), int(r["total_us"]))
             for r in query(ctl, "SELECT * FROM sys.wait_stats") if r["core"] == "NULL"}
    m = meta_all(ctl.conn)
    return {"waits": waits, "io": proc_io(pid),
            "meta": {k: m.get(k, 0) for k in ["pool_would_wait", "pool_misses", "pool_hits",
                                             "contention_miss_reruns", "disk_queue_full",
                                             "disk_queue_submitted", "warm_parks"]
                     + [k for k in m if k.startswith("warm_")]}}


def deltas(s0, s1):
    out = {"waits": {}, "meta": {k: s1["meta"][k] - s0["meta"][k] for k in s1["meta"]},
           "read_bytes": s1["io"]["read_bytes"] - s0["io"]["read_bytes"],
           "write_bytes": s1["io"]["write_bytes"] - s0["io"]["write_bytes"]}
    for e, (n, us) in s1["waits"].items():
        n0, us0 = s0["waits"].get(e, (0, 0))
        if n != n0 or us != us0:
            out["waits"][e] = {"count": n - n0, "total_us": us - us0}
    reads = sum(out["waits"].get(e, {}).get("count", 0)
                for e in ("io.page_read", "io.var_heap_read"))
    out["reads_on_a_core"] = reads - out["meta"]["contention_miss_reruns"] - out["meta"]["warm_parks"]
    return out


def ash_since(ctl, from_us):
    """Samples by event since `from_us`, the server's own monotonic clock."""
    return dict(collections.Counter(
        r["event"] for r in query(ctl, "SELECT sample_ts_us, event FROM sys.ash")
        if int(r["sample_ts_us"]) >= from_us))


def slice_named(spec):
    """`<arm>[/<option>...]:<K>` as a slice: what `run_mount` puts in its plan."""
    name, k = spec.split(":")
    arm, *options = name.split("/")
    closed, kind = arm[0] == "T", arm[1] if arm[0] == "T" else arm[0]
    out = {"arm": name, "k": int(k), "closed": closed, "gap": 0 if closed else int(arm[1:] or 0),
           "ask": {"A": "", "W": "warm"}.get(kind, "select"), "split": kind in "BC",
           "wrong": kind == "C", "group": "g" in options, "probe": {}}
    if kind not in "ABCOW":
        raise SystemExit(f"no arm {spec!r}")
    for o in options:
        if o != "g":
            out["probe"][{"b": "budget", "u": "usage"}[o[0]]] = int(o[1:])
    return out


def slices_of(args, rnd, rng):
    """The arms of one round in the order they run, the closed ones last."""
    if args.slices:
        out = [slice_named(s) for s in args.slices]
        opens = [s for s in out if not s["closed"]]
        closeds = [s for s in out if s["closed"]] if rnd <= args.closed_rounds else []
        rng.shuffle(opens)
        return opens + (closeds if rnd % 2 else closeds[::-1])
    names = []
    for k in args.sets:
        names += [f"A:{k}"] + [f"B{g}:{k}" for g in args.gaps]
        names += [f"O{args.one_gap}:{k}"] if k > 1 else []
        names += [f"C{args.one_gap}:{k}"]
        names += [f"TA:{k}", f"TB:{k}"] if k in args.closed_sets else []
    rng.shuffle(names)  # as S1 drew it: one seed, one order
    return sorted(map(slice_named, names), key=lambda s: s["closed"])


def set_probe(args, probe):
    """The probe build's two words: the hint budget, and a hinted page's usage."""
    if args.probe:
        with open(args.probe, "r+b") as f:
            f.write(struct.pack("<II", probe.get("budget", 64), probe.get("usage", 1)))
    elif probe:
        raise SystemExit("a slice with /b or /u needs --probe")


def device_gate(args, rested, log):
    """`DEV-GATED`: idle, then a probe within 90 % of the rested rate."""
    time.sleep(args.rest)
    for _ in range(10):
        got = probe_device(args.data, args.probe_reads, time.time_ns() & 0xffff)
        log.append(got)
        if rested is None or rested["p50_us"] / got["p50_us"] >= 0.9:
            return got
        time.sleep(30)
    raise SystemExit(f"DEV-GATED: the device did not come back to 90 %: {log}")


def run_mount(args, cores, device_read_s, results):
    wd = os.path.join(args.workdir, f"c{cores}")
    shutil.rmtree(wd, ignore_errors=True)
    os.makedirs(wd)
    cached0 = drop_cache(args.data)
    proc, err, ctl, pid, _log = start_server(args, wd, f"c{cores}", cores, args.frames, True)
    clients = []
    try:
        # A whole walk fills the pool, so the server's anonymous memory is at
        # its ceiling when the limit is written over it.
        query(ctl, f"SELECT id FROM {TABLE} WHERE c0 = -1")
        with open(os.path.join(cgroup_dir(pid), "memory.max"), "w") as f:
            f.write(str(rss_anon_kb(pid) * 1024 + args.mem_slack_mb * (1 << 20)))
        shared = os.path.join(wd, "shared")
        with open(shared, "wb") as f:
            f.write(bytes(8))
        roles = [("writer", 0)] + [("hot", i) for i in range(args.hot)] + \
            [("asker", i) for i in range(args.askers)]
        cpus = args.client_cpus.split(",")
        for n, (role, index) in enumerate(roles):
            # The hot sessions sit on the writer's core, the asker off it. A
            # session that declares a level is moved, so it connects anywhere.
            level = "analytic" if cores > 1 and role != "asker" else ""
            core = 0 if cores == 1 else (1 + index % (cores - 1) if role == "asker" else -1)
            clients.append((role, subprocess.Popen(
                ["taskset", "-c", cpus[n % len(cpus)], sys.executable, os.path.abspath(__file__),
                 "--client", "--role", role, "--index", str(index), "--core", str(core),
                 "--level", level,
                 "--port", str(args.port), "--rows", str(args.rows), "--shared", shared,
                 "--hot-keys", str(args.hot_keys), "--hot", str(args.hot),
                 "--hot-rate", str(args.hot_rate), "--ahead", str(args.ahead),
                 "--askers", str(args.askers)],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)))
        for role, p in clients:
            if not p.stdout.readline():
                raise SystemExit(f"{role} did not connect")
        for rnd in range(1, args.rounds + 1):
            last = rnd == args.rounds
            if last:
                must(ctl, "SET ASH INTERVAL_MS 100")  # bench/README.md: the last run's waits
            rng = random.Random(f"{args.seed}:{cores}:{rnd}")
            for at, one in enumerate(slices_of(args, rnd, rng)):
                arm, k, gap, closed = one["arm"], one["k"], one["gap"], one["closed"]
                set_probe(args, one["probe"])
                plan = {**one, "gap_s": gap * device_read_s, "seconds": args.seconds,
                        "interval": max(args.min_interval_ms / 1000, k * device_read_s / args.util),
                        "seed": f"{args.seed}:{cores}:{rnd}:{at}",
                        "start": time.time() + 0.3 + gap * device_read_s}
                with open(shared, "r+b") as f:
                    f.write(bytes(8))
                ash_from = time.clock_gettime_ns(time.CLOCK_MONOTONIC) // 1000
                s0 = snapshot(ctl, pid)
                for _role, p in clients:
                    p.stdin.write(json.dumps(plan) + "\n")
                    p.stdin.flush()
                lines = [(role, p.stdout.readline()) for role, p in clients]
                if not all(line for _role, line in lines):
                    raise SystemExit(f"a session ended inside {arm} k={k}: the server "
                                     f"{'is up' if proc.poll() is None else 'is gone'} "
                                     "(gone: the scope's memory limit, `--mem-slack-mb`)")
                outs = [(role, json.loads(line)) for role, line in lines]
                d = deltas(s0, snapshot(ctl, pid))
                writer = next(o for r, o in outs if r == "writer")
                askers = [o for r, o in outs if r == "asker"]
                hot = [x for r, o in outs if r == "hot" for x in o["late"]]
                row = {"cores": cores, "round": rnd, "at": at, "arm": arm, "k": k,
                       "loadavg": os.getloadavg()[0],
                       "gap_reads": gap, "interval_ms": round(plan["interval"] * 1000, 3),
                       "batches": len(writer["lat"]),
                       "batches_s": round(len(writer["lat"]) / max(writer["span_s"], 1e-9), 1),
                       "writer_service": pct(writer["lat"]), "writer_late": pct(writer["late"]),
                       "asker_service": pct([x for o in askers for x in o["lat"]]),
                       "asker_late": pct([x for o in askers for x in o["late"]]),
                       "hot_late": pct(hot),
                       "errors": sum(o["errors"] for _r, o in outs),
                       "wrong_reply": writer["wrong_reply"],
                       "unsent": {"writer": writer["unsent"], "asker": sum(o["unsent"] for o in askers),
                                  "hot": sum(o["unsent"] for r, o in outs if r == "hot")},
                       "asker_skipped": sum(o["skipped"] for o in askers),
                       "first_error": next((o["first_error"] for _r, o in outs
                                            if o["first_error"]), None),
                       "cores_seen": [(r, o.get("core")) for r, o in outs if "core" in o], **d}
                if last:
                    row["ash"] = ash_since(ctl, ash_from)
                results.append(row)
                if args.out:  # a mount that dies keeps the slices before it
                    with open(os.path.join(args.out, "slices.jsonl"), "a") as f:
                        f.write(json.dumps(row) + "\n")
                if closed:
                    # What a closed slice left to write back is not the next one's.
                    must(ctl, "SYNC")
                    time.sleep(args.settle)
                w, h = row["writer_late"], row["hot_late"]
                print(f"c{cores} r{rnd} {arm:<7} k={k:<3} batches/s={row['batches_s']:<8} "
                      f"writer p50={w.get('p50_us')} p99={w.get('p99_us')} "
                      f"hot p50={h.get('p50_us')} p99={h.get('p99_us')} "
                      f"core_reads={d['reads_on_a_core']} "
                      f"parks={d['meta']['contention_miss_reruns']}+{d['meta']['warm_parks']} "
                      f"unsent={sum(row['unsent'].values())} "
                      f"errors={row['errors']} wrong={row['wrong_reply']} "
                      f"cores={sorted({(r, int(c)) for r, c in row['cores_seen']})}", flush=True)
        return {"cores": cores, "cached_before_mount": round(cached0, 4),
                "cached_after": round(cached_fraction(args.data), 4)}
    finally:
        for _role, p in clients:
            p.stdin.close()
            try:
                p.wait(20)
            except subprocess.TimeoutExpired:
                p.kill()
        stop_server(proc, err)


# ---- the table ---------------------------------------------------------------

def summary(results):
    """Each arm against its closed or open A of the same round, `cores` and K:
    the three rounds' ratios, which the gate (Q1) reads one by one."""
    by = {(r["cores"], r["k"], r["arm"], r["round"]): r for r in results}
    rounds = sorted({r["round"] for r in results})
    lines = ["| cores | K | arm | batches/s | writer p50 us | writer p99 us | hot p50 us "
             "| hot p99 us | reads on a core | p99 / A, by round | tput / A, by round |",
             "|---|---|---|---|---|---|---|---|---|---|---|"]

    def med(xs):
        xs = sorted(xs)
        return xs[len(xs) // 2]

    for cores, k, arm in sorted({key[:3] for key in by}):
        base = "TA" if arm.startswith("T") else "A"
        base += "/g" if arm.endswith("/g") else ""
        rows = [by[(cores, k, arm, r)] for r in rounds if (cores, k, arm, r) in by]
        ratio = lambda f: " ".join(  # noqa: E731
            f"{f(by[(cores, k, arm, r)]) / f(by[(cores, k, base, r)]):.2f}" for r in rounds
            if (cores, k, arm, r) in by and (cores, k, base, r) in by)
        lines.append(
            f"| {cores} | {k} | {arm} | {med([r['batches_s'] for r in rows])} "
            f"| {med([r['writer_late']['p50_us'] for r in rows])} "
            f"| {med([r['writer_late']['p99_us'] for r in rows])} "
            f"| {med([r['hot_late']['p50_us'] for r in rows])} "
            f"| {med([r['hot_late']['p99_us'] for r in rows])} "
            f"| {med([r['reads_on_a_core'] for r in rows])} "
            f"| {ratio(lambda r: r['writer_late']['p99_us'])} "
            f"| {ratio(lambda r: r['batches_s'])} |")
    return "\n".join(lines)


def load(args):
    wd = os.path.join(args.workdir, "load")
    os.makedirs(wd, exist_ok=True)
    proc, err, be, _pid, _log = start_server(args, wd, "load", 1, args.rows // 5, False)
    must(be, f"CREATE TABLE {TABLE} (id int64, c0 int64, pad char({args.pad})) BTREE")
    pad = "x" * args.pad
    for at in range(1, args.rows + 1, 100):
        must(be, f"INSERT INTO {TABLE} VALUES " + ", ".join(
            f"({i}, {i}, '{pad}')" for i in range(at, min(at + 100, args.rows + 1))))
    stop_server(proc, err, be)


def main():
    ints = lambda s: [int(x) for x in s.split(",")]  # noqa: E731
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bin")
    p.add_argument("--port", type=int, required=True)
    p.add_argument("--workdir", default=os.path.expanduser("~/bench-runs/io-ae-001/s1"))
    p.add_argument("--out")
    p.add_argument("--cores", type=ints, default=[1, 4])
    p.add_argument("--sets", type=ints, default=[1, 8, 64], help="K, keys a batch")
    p.add_argument("--closed-sets", type=ints, default=[1, 8],
                   help="the K of TA and TB; at 64 the write-back broke the rig at 4 cores")
    p.add_argument("--gaps", type=ints, default=[0, 1, 10, 100], help="in device reads")
    p.add_argument("--one-gap", type=int, default=10, help="the gap of O and C")
    p.add_argument("--askers", type=int, default=8)
    p.add_argument("--ahead", type=int, default=4, help="TB: batches in front of the writer")
    p.add_argument("--slices", type=lambda s: s.split(","), help="a round's arms, `W10:64,TA:8`")
    p.add_argument("--closed-rounds", type=int, default=1 << 30,
                   help="with --slices: the closed arms run in the first so many rounds")
    p.add_argument("--probe", help="the file a probe build maps (KDS_WARM_PROBE)")
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--seconds", type=float, default=4.0)
    p.add_argument("--settle", type=float, default=3.0)
    p.add_argument("--util", type=float, default=0.1,
                   help="the share of an open batch's interval its device reads would fill; at "
                        "0.4 the pages written back and logged stalled the reads by tens of ms")
    p.add_argument("--min-interval-ms", type=float, default=2.0)
    p.add_argument("--rows", type=int, default=900_000)
    p.add_argument("--pad", type=int, default=1000)
    p.add_argument("--frames", type=int, default=16384)
    p.add_argument("--mem-slack-mb", type=int, default=256,
                   help="over the anonymous memory; at 32 the log's dirty cache had the "
                        "server killed, and at 128 in a closed K = 64 slice of 4 cores")
    p.add_argument("--hot", type=int, default=2)
    p.add_argument("--hot-rate", type=float, default=500.0, help="reads a second, each")
    p.add_argument("--hot-keys", type=int, default=700)
    p.add_argument("--rest", type=float, default=90.0)
    p.add_argument("--rested-us", type=float,
                   help="the rested probe's p50 the first mount is gated on too; without it the "
                        "first probe is taken as rested, and S4's was read at half the drive's rate")
    p.add_argument("--probe-reads", type=int, default=4000)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--server-cpu", default="1")
    p.add_argument("--server-cpus4", default="0,1,2,3")
    p.add_argument("--client-cpus", default="4,5,6,8,9,10,11,12,13,14,15",
                   help="the writer's, the point readers', then the askers'")
    p.add_argument("--keep-data", action="store_true", help="reuse the workdir's loaded file")
    p.add_argument("--client", action="store_true", help=argparse.SUPPRESS)
    p.add_argument("--role", help=argparse.SUPPRESS)
    p.add_argument("--index", type=int, default=0, help=argparse.SUPPRESS)
    p.add_argument("--core", type=int, default=0, help=argparse.SUPPRESS)
    p.add_argument("--level", default="", help=argparse.SUPPRESS)
    p.add_argument("--shared", help=argparse.SUPPRESS)
    args = p.parse_args()
    if args.client:
        return client(args)

    # Every session's; the control one's `SYNC` waits out a closed slice's write-back.
    os.environ.setdefault("KDS_CLIENT_TIMEOUT", "120")
    args.workdir = os.path.abspath(os.path.expanduser(args.workdir))
    os.makedirs(args.workdir, exist_ok=True)
    args.data = os.path.join(args.workdir, "ae.db")
    if args.out:
        os.makedirs(args.out, exist_ok=True)
        open(os.path.join(args.out, "slices.jsonl"), "w").close()
    t0 = time.time()
    if not (args.keep_data and os.path.exists(args.data)):
        for name in os.listdir(args.workdir):
            if name.startswith("ae.db"):
                path = os.path.join(args.workdir, name)
                shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)
        load(args)
    print(f"loaded in {time.time() - t0:.0f} s, {os.path.getsize(args.data) >> 20} MiB", flush=True)

    if args.probe:
        with open(args.probe, "wb") as f:
            f.write(struct.pack("<II", 64, 1))
        os.environ["KDS_WARM_PROBE"] = os.path.abspath(args.probe)  # the server inherits it
    probes, results, mounts = [], [], []
    before = host_state()
    rested = device_gate(args, {"p50_us": args.rested_us} if args.rested_us else None, probes)
    device_read_s = rested["p50_us"] / 1e6
    print(f"device read p50 {rested['p50_us']} us", flush=True)
    for n, cores in enumerate(args.cores):
        if n:
            device_gate(args, rested, probes)
        mounts.append(run_mount(args, cores, device_read_s, results))
    probes.append(probe_device(args.data, args.probe_reads, 7))
    table = summary(results)
    print(table)
    if args.out:
        doc = {"args": {k: v for k, v in vars(args).items() if k != "client"}, "probes": probes,
               "mounts": mounts, "device": data_device(args.data), "host_before": before,
               "host_after": host_state(), "wall_s": round(time.time() - t0, 1)}
        with open(os.path.join(args.out, "s1.json"), "w") as f:
            json.dump(doc, f)
        with open(os.path.join(args.out, "table.md"), "w") as f:
            f.write(table + "\n")


if __name__ == "__main__":
    main()
