#!/usr/bin/env python3
"""FA-S0's census: how long each thing that does not give its reactor back
holds it, one cell an entry, in one harness.

`instructions/v3.5.0/workorder-fa-what-still-stops-a-core.md` §4 (FA-S0). One
template volume is loaded once; **every cell mounts its own copy**, and a cell
that needs a state built first (a dropped column, a long catalog) builds it in
a *setup* server that is stopped before the *measuring* server starts.

Why two servers a cell: a reactor's longest-hold fields (`sched_hold_*_longest`,
`sched_<group>_longest_poll_us`, `sched_longest_unpolled_us`) are maxima for the
scheduler's life and nothing resets them. So the measuring server does only
this: mount, one resident-making walk of what the cell touches, a quiet 2 s
beside the probe, the cell's action, 1 s more. `sys.meta` is read on every core
before the action (`m0`) and after it (`m1`): a longest field that moved is the
action's, one that did not says only "no longer than `m0`'s", and the counts
over 10 ms / 100 ms / 1 s are deltas.

What is read, per core:

    hold     one reactor iteration less its idle block (`sched_hold_out_run_*`,
             and `_in_run_*` for the iterations a checkpoint run overlapped)
    fg/sys   the longest single task poll of the `foreground` / `system` group
    unpolled the longest stretch of one iteration no poll accounts for: timer
             callbacks, the post-task drain

and from the client side a **probe**: one session sending a tuple key `SELECT`
of a resident row open-loop at `--probe-rate`, its latency taken from the due
instant, cut to the action's interval. At `cores > 1` the probe is asked onto
the action's core at connect and may be moved by the placer; both cores are
recorded.

Cells (`--cells`, default all; `--list` prints them with their entries):
see `CELLS` below. The cold cells (`cold_*`) run on a pool a quarter of the
volume, the page cache dropped before the mount and then again every
`--drop-interval-ms` for the cell's life by a thread of this driver
(`posix_fadvise(DONTNEED)`, which drops clean pages only). **Not** the memory
limit `tools/dt_s0_premise.py` uses: under it a write cell's server was killed
by the cgroup's OOM killer, and a hold measured there could be the limit's
reclaim. What the dropper leaves: a page read less than one interval ago, and
whatever read-ahead brought in since the last drop.

    tools/fa_s0_census.py --bin <copy of build-release/kds_server> --port P \\
        --workdir ~/bench-runs/fa/s0 --out bench/<version>/archive/<name>
"""

import argparse
import json
import os
import random
import shutil
import socket
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bb_overhead_benchmark import host_state, meta_all  # noqa: E402
from ba_census import Kds, data_device  # noqa: E402
from bl_mixed import connect_on, meta_on, must, pct  # noqa: E402
from dt_s0_premise import (cached_fraction, drop_cache, probe_device, query,  # noqa: E402
                           warm_cache)

PAGE = 8192
HOT_ROWS = 10_000
STRIPES = 8
STRIPE_ROWS = 1000
CAT_TABLES = 2000
CAT_PATTERNS = 1500


# ---- servers ----------------------------------------------------------------

def start_server(args, wd, tag, cores, frames, extra=None):
    conf = os.path.join(wd, f"{tag}.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {os.path.join(wd, 'fa.db')}\nport = {args.port}\ncores = {cores}\n"
                f"buffer_pool_frames = {frames}\nlog_file = {tag}.s.log\nlog_dir = {wd}\n")
        merged = {"durability": "relaxed", "log_level": "warn"}
        merged.update(extra or {})
        for k, v in merged.items():
            f.write(f"{k} = {v}\n")
        cpus = args.server_cpus4 if cores > 1 else args.server_cpu
        if cpus:
            f.write(f"reactor_cpus = {cpus}\n")
    with socket.socket() as s:
        if s.connect_ex(("127.0.0.1", args.port)) == 0:
            raise SystemExit(f"port {args.port} is already in use; choose another with --port")
    err = open(os.path.join(wd, f"{tag}.stderr"), "w")
    proc = subprocess.Popen([args.bin, "--config", conf], stdout=err, stderr=subprocess.STDOUT)
    deadline = time.time() + 120
    while True:
        try:
            return proc, err, Kds(args.port), conf
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                err.close()
                raise SystemExit(f"server did not listen; see {wd}/{tag}.stderr")
            time.sleep(0.05)


def stop_server(proc, err, be):
    try:
        be.conn.send_command("STOP")
    except (OSError, ConnectionError):
        pass
    try:
        proc.wait(300)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait()
    err.close()


class Dropper(threading.Thread):
    """Drops the data file's clean pages from the page cache every `interval`
    seconds until stopped, so a page the pool does not hold is read from the
    device. No `fsync`: that would be this driver writing the server's file."""

    def __init__(self, path, interval):
        super().__init__(daemon=True)
        self.path, self.interval = path, interval
        self.calls = 0
        self.halt = threading.Event()

    def run(self):
        fd = os.open(self.path, os.O_RDONLY)
        try:
            while not self.halt.wait(self.interval):
                os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
                self.calls += 1
        finally:
            os.close(fd)

    def stop(self):
        self.halt.set()
        self.join()
        return self.calls


def pages_of(wd):
    return os.path.getsize(os.path.join(wd, "fa.db")) // PAGE


# ---- the template -----------------------------------------------------------

def batches(n, size, first=1):
    for at in range(first, n + 1, size):
        yield range(at, min(at + size, n + 1))


def load_template(args, wd):
    """Everything every cell reads. Loaded at `cores = 1`, `relaxed`."""
    proc, err, be, _ = start_server(args, wd, "load", 1, args.load_frames)
    t0 = time.time()
    n = args.rows
    pad180, pad100 = "x" * 180, "y" * 100
    must(be, "CREATE TABLE fa_hot (id int64, c0 int64) BTREE")
    for ids in batches(HOT_ROWS, 500):
        must(be, "INSERT INTO fa_hot VALUES " + ", ".join(f"({i}, {i})" for i in ids))
    must(be, "CREATE TABLE fa_big (id int64, c0 int64, grp int64, pad char(180)) BTREE")
    for ids in batches(n, args.load_batch):
        must(be, "INSERT INTO fa_big VALUES " + ", ".join(
            f"({i}, {i}, {i % 8}, '{pad180}')" for i in ids))
    # Eight values: one equality names an eighth of the relation, under
    # `max_locks_per_txn` (65,536) up to 524,288 rows, so a write through the
    # index collects its keys rather than declining to the walk.
    must(be, "CREATE INDEX fa_big_grp ON fa_big(grp)")
    must(be, "CREATE TABLE fa_parent (id int64, v int64) BTREE")
    must(be, "INSERT INTO fa_parent VALUES " + ", ".join(f"({i}, {i})" for i in range(1, 1001)))
    # No child names parent 1000, and the child's fk column has no Cabin and
    # no index: a DELETE of parent 1000 walks the child whole and finds none.
    must(be, "CREATE TABLE fa_child (id int64, parent_id int64 REFERENCES fa_parent, "
             "pad char(180)) BTREE")
    for ids in batches(n, args.load_batch):
        must(be, "INSERT INTO fa_child VALUES " + ", ".join(
            f"({i}, {1 + i % 999}, '{pad180}')" for i in ids))
    must(be, "CREATE TABLE fa_ins (id int64, c0 int64, c1 int64) BTREE")
    must(be, "CREATE TABLE fa_cols (id int64, c0 int64, c1 int64, pad char(100)) BTREE SPARE 2")
    for ids in batches(n, args.load_batch):
        must(be, "INSERT INTO fa_cols VALUES " + ", ".join(
            f"({i}, {i % 1000}, {i}, '{pad100}')" for i in ids))
    must(be, "CREATE TABLE fa_assert (id int64, g int64, v int64) BTREE")
    must(be, "CREATE ASSERTION fa_cap ON fa_assert GROUP BY (g) CHECK COUNT(*) <= 100000000")
    must(be, "CREATE TABLE fa_w (id int64, c0 int64) BTREE")
    for ids in batches(STRIPES * STRIPE_ROWS, 500):
        must(be, "INSERT INTO fa_w VALUES " + ", ".join(f"({i}, 0)" for i in ids))
    took = time.time() - t0
    stop_server(proc, err, be)
    return {"load_s": round(took, 1), "rows": n, "data_pages": pages_of(wd),
            "data_bytes": os.path.getsize(os.path.join(wd, "fa.db"))}


def grow_catalog(args, wd):
    """The catalog template: `CAT_TABLES` relations and `CAT_PATTERNS` opted
    shapes over the first of them (five shapes a relation)."""
    proc, err, be, _ = start_server(args, wd, "cat", 1, args.load_frames)
    t0 = time.time()
    for i in range(CAT_TABLES):
        must(be, f"CREATE TABLE fa_t{i} (id int64, a int64, b int64, c int64, d int64) BTREE")
    shapes = ["id = 1", "id = 1 AND a = 1", "id = 1 AND b = 1", "id = 1 AND c = 1",
              "id = 1 AND d = 1"]
    opted = 0
    for i in range(CAT_PATTERNS // len(shapes)):
        for w in shapes:
            must(be, f"WAYSTONE ON SELECT id FROM fa_t{i} WHERE {w}")
            opted += 1
    took = time.time() - t0
    stop_server(proc, err, be)
    return {"catalog_s": round(took, 1), "tables": CAT_TABLES, "opted": opted,
            "data_pages": pages_of(wd)}


# ---- the probe: its own process ----------------------------------------------

def probe_main(args):
    be = connect_on(args.port, args.core)
    core0 = meta_all(be.conn).get("core")
    interval = 1.0 / args.probe_rate
    rng = random.Random(7919)
    samples = []
    errors = 0
    due = time.monotonic() + interval
    while not os.path.exists(args.stop_file):
        # Slept to within 1 ms of the due instant, then spun: a sleep's
        # wake-up on this host is late by about 0.5 ms, which would be the
        # probe's floor. The probe has a CPU of its own (`--client-cpus`).
        now = time.monotonic()
        if due - now > 0.001:
            time.sleep(due - now - 0.001)
        while time.monotonic() < due:
            pass
        key = rng.randint(1, HOT_ROWS)
        _r, kind, _err = be.run(f"SELECT id, c0 FROM fa_hot WHERE id = {key}")
        t1 = time.monotonic()
        if kind:
            errors += 1
        samples.append((due, t1 - due))
        due += interval
        # A stall longer than the interval leaves a backlog of due instants;
        # they are sent at once and each is charged from its own due instant.
    out = {"core_start": core0, "core_end": meta_all(be.conn).get("core"), "errors": errors,
           "samples": samples}
    with open(args.probe_out, "w") as f:
        json.dump(out, f)


# ---- actions ----------------------------------------------------------------
#
# An action takes the control session `be` (on core 0 at `cores = 1`, on the
# action's core otherwise) and returns a dict for the record. It runs between
# the two `sys.meta` reads.

def reply(be, sql, n=160):
    """One statement's answer for the record: its head, and `refused` -
    `None`, `"refused"` or `"error"` - which `line()` prints, so a hold is
    never shown beside a statement that did nothing."""
    r, kind, e = be.run(sql)
    return {"reply": (r if r is not None else str(e))[:n], "refused": kind}


def one(sql):
    def run(args, be):
        return reply(be, sql(args) if callable(sql) else sql)
    return run


def spaced(args, k):
    step = max(1, args.rows // k)
    return ", ".join(str(1 + i * step) for i in range(k))


def act_ins_values(args, be):
    rows = ", ".join(f"({i}, {i}, {i})" for i in range(1, args.insert_rows + 1))
    return dict(reply(be, "INSERT INTO fa_ins VALUES " + rows), rows=args.insert_rows)


def act_upd_one(args, be):
    rng = random.Random(11)
    lat = []
    for _ in range(200):
        t0 = time.monotonic()
        must(be, f"UPDATE fa_big SET c0 = c0 WHERE id = {rng.randint(1, args.rows)}")
        lat.append(time.monotonic() - t0)
    return {"statements": 200, "lat": pct(lat)}


def act_for_update(args, be):
    must(be, "BEGIN")
    out = reply(be, "SELECT id FROM fa_big WHERE c0 = -1 FOR UPDATE")
    out["commit"] = reply(be, "COMMIT", 40)
    return out


def workers(args, n, seconds, sql_of):
    """`n` sessions, each sending `sql_of(index, done)` in a closed loop for
    `seconds`. Asked onto the action's core at connect; at `cores > 1` the
    placer may spread them from their first transaction head on. Returns the
    counts."""
    counts = [0] * n
    errors = [0] * n
    first = [None] * n
    stop_at = time.monotonic() + seconds

    def loop(i):
        be = connect_on(args.port, args.action_core)
        while time.monotonic() < stop_at:
            _r, kind, err = be.run(sql_of(i, counts[i]))
            if kind:
                errors[i] += 1
                first[i] = first[i] or err
            else:
                counts[i] += 1
        be.conn.close()

    ts = [threading.Thread(target=loop, args=(i,)) for i in range(n)]
    for t in ts:
        t.start()
    for t in ts:
        t.join()
    return {"sessions": n, "seconds": seconds, "statements": sum(counts),
            "errors": sum(errors), "first_error": next((e for e in first if e), None)}


def act_commits(args, be):
    # Each session its own stripe of `fa_w`, so no two meet on a row.
    return workers(args, STRIPES, args.load_seconds, lambda i, k: (
        f"UPDATE fa_w SET c0 = c0 + 1 WHERE id = {1 + i * STRIPE_ROWS + k % STRIPE_ROWS}"))


def act_carve(args, be):
    return workers(args, STRIPES, args.load_seconds, lambda i, k: (
        f"INSERT INTO fa_ins VALUES ({1 + i * 10_000_000 + k}, {k}, {i})"))


def act_cold_upd(args, be):
    rng = [random.Random(101 + i) for i in range(2)]
    return workers(args, 2, args.load_seconds, lambda i, k: (
        f"UPDATE fa_big SET c0 = c0 WHERE id = {rng[i].randint(1, args.rows)}"))


def prep_purge_cols(args, be):
    must(be, "ALTER TABLE fa_cols DROP COLUMN c1")


def act_waystone(args, be):
    out = []
    for sql in ("WAYSTONE ON SELECT id FROM fa_hot WHERE id = 1 AND c0 = 1",
                "WAYSTONE OFF SELECT id FROM fa_hot WHERE id = 1 AND c0 = 1"):
        t0 = time.monotonic()
        got = reply(be, sql, 100)
        out.append(dict(got, sql=sql[:12], s=round(time.monotonic() - t0, 6)))
    return {"statements": out, "refused": next((o["refused"] for o in out if o["refused"]), None)}


def act_cat_purge(args, be):
    # Each drop leaves delete marks in the catalog chains; core 0's 50 ms tick
    # sweeps them once they settle, walking every chain.
    for i in range(CAT_TABLES - 50, CAT_TABLES):
        must(be, f"DROP TABLE fa_t{i}")
    time.sleep(3.0)
    return {"dropped": 50}


def act_cabin_seed(args, be):
    """The controller's CREATE of a first-time column: one value probed until
    the Cabin's row reads ACTIVE.

    **This build walks nothing** (`cabin_optimizer_exec.cpp`'s `ApplyCreate`:
    a first-time column has no sighted value to seed), so the cell shows what
    a create costs its core and not KG-054's stall. That stall is an EXTEND's
    seeded build - one whole-relation walk in the tick's callback - and an
    extend needs coverage misses, which only a statement run under an
    administrator's plan naming the Cabin records (`cabin-controller.md`
    PO11). No cell here writes such a plan: the walk is not provoked.
    """
    must(be, "SET CABIN_OPTIMIZER ON")
    t0 = time.monotonic()
    probes = 0
    mine = ""
    while time.monotonic() - t0 < args.cabin_wait and ",ACTIVE," not in mine:
        for _ in range(4):
            must(be, "SELECT id FROM fa_cols WHERE c0 = 7")
            probes += 1
        state = be.conn.send_command("SHOW CABIN_OPTIMIZER")
        mine = next((r for r in state.split("\\n") if ",fa_cols," in r), "")
    # One more snapshot interval, so the tick that created it has returned.
    time.sleep(1.0)
    return {"probes": probes, "waited_s": round(time.monotonic() - t0, 2),
            "built": ",ACTIVE," in mine, "row": mine[:300]}


def act_assert_pending(args, be):
    must(be, "BEGIN")
    n = args.reservations
    for ids in batches(n, 1000):
        must(be, "INSERT INTO fa_assert VALUES " + ", ".join(
            f"({i}, {i % 100}, {i})" for i in ids))
    # Held open across several cadence checkpoints (`checkpoint_interval_ms`).
    time.sleep(3.0)
    return dict(reply(be, "COMMIT", 80), rows=n)


JOIN = "SELECT h.id FROM fa_hot AS h JOIN fa_cols AS b ON b.c0 = h.c0 WHERE "

# name: (entry, stage, cores, conf extras, prep, action, relations made resident,
#        template, pool, what the cell is)
CELLS = {
    "floor": ("-", "-", (1, 4), {}, None, lambda a, b: (time.sleep(2.0), {})[1],
              ["fa_hot"], "tpl", "all", "the probe alone"),
    "ins_values": ("KG-087", "S1", (1, 4), {}, None, act_ins_values, ["fa_hot"], "tpl", "all",
                   "one INSERT ... VALUES of --insert-rows rows"),
    "ins_values_16k": ("KG-087", "S1", (1,), {"max_insert_rows": 16384}, None,
                       lambda a, b: act_ins_values(argparse.Namespace(insert_rows=16384), b),
                       ["fa_hot"], "tpl", "all",
                       "one INSERT ... VALUES of 16,384 rows, max_insert_rows raised to admit it"),
    "ins_select": ("KG-087", "S1", (1, 4), {}, None,
                   one("INSERT INTO fa_ins SELECT id, c0, grp FROM fa_big WHERE c0 <= 1024"),
                   ["fa_hot", "fa_big"], "tpl", "all",
                   "INSERT ... SELECT: the source a whole walk of fa_big, 1,024 rows placed"),
    "upd_one": ("KG-087", "S1", (1,), {}, None, act_upd_one, ["fa_hot", "fa_big"], "tpl", "all",
                "200 writes by one key (the floor of a write)"),
    "upd_index": ("KG-087", "S1", (1, 4), {}, None,
                  one("UPDATE fa_big SET c0 = c0 WHERE grp = 1"),
                  ["fa_hot", "fa_big"], "tpl", "all",
                  "a write found through an index: an eighth of fa_big collected, then written"),
    "upd_subq": ("KG-087", "S1", (1, 4), {}, None,
                 one("UPDATE fa_big SET c0 = c0 WHERE c0 = -1 AND id IN "
                     "(SELECT id FROM fa_hot WHERE c0 = -5)"),
                 ["fa_hot", "fa_big"], "tpl", "all",
                 "a write whose WHERE holds a subquery: the read pass over fa_big"),
    "del_parent": ("KG-087", "S1", (1, 4), {}, None, one("DELETE FROM fa_parent WHERE id = 1000"),
                   ["fa_hot", "fa_child"], "tpl", "all",
                   "a parent DELETE: the reverse foreign-key check walks fa_child whole"),
    "for_update": ("KG-087", "S1", (1, 4), {}, None, act_for_update, ["fa_hot", "fa_big"], "tpl",
                   "all", "a locking read's walk of fa_big, matching nothing"),
    "index_walk": ("KG-087", "S1", (1, 4), {}, None,
                   one("SELECT id FROM fa_big WHERE grp = 1 AND c0 = -1"),
                   ["fa_hot", "fa_big"], "tpl", "all",
                   "an index walk over an eighth of fa_big's entries, each row resolved"),
    "join_walk": ("KG-087", "S1", (1, 4), {"join_build_max_rows": 0}, None,
                  one(JOIN + "h.id <= 8"), ["fa_hot", "fa_cols"], "tpl", "all",
                  "a join's inner walk of fa_cols under one outer page, 8 outer rows, no build"),
    "set_4096": ("KG-320", "S1", (1, 4), {}, None,
                 one(lambda a: f"SELECT id FROM fa_big WHERE id IN ({spaced(a, 4096)})"),
                 ["fa_hot", "fa_big"], "tpl", "all", "a statement driven by a 4,096-value set"),
    "set_join": ("KG-320", "S1", (1, 4), {"join_build_max_rows": 0}, None,
                 one(JOIN + "h.id IN (1, 2, 3, 4, 5, 6, 7, 8)"), ["fa_hot", "fa_cols"], "tpl",
                 "all", "a set of 8 driving an inner walk of fa_cols: values times the chain"),
    "upd_list": ("KG-316", "S1", (1, 4), {}, None,
                 one(lambda a: f"UPDATE fa_big SET c0 = c0 WHERE id IN ({spaced(a, 4096)})"),
                 ["fa_hot", "fa_big"], "tpl", "all", "a write by a 4,096-key list (sliced by DT)"),
    "cold_upd": ("KG-089 KG-092", "S2", (1,), {}, None, act_cold_upd, ["fa_hot"], "tpl", "cold",
                 "writes by one key, 2 sessions closed-loop, over a relation four times the "
                 "pool, the page cache dropped every --drop-interval-ms"),
    "cold_rev": ("KG-340", "S2", (1,), {}, None,
                 one("SELECT id FROM fa_big WHERE c0 = -1 ORDER BY id DESC LIMIT 1"),
                 ["fa_hot"], "tpl", "cold", "a reverse walk of a cold fa_big"),
    "cold_fwd": ("KG-093", "S2", (1,), {}, None, one("SELECT id FROM fa_big WHERE c0 = -1"),
                 ["fa_hot"], "tpl", "cold", "a forward walk of a cold fa_big: the read that leaves"),
    # FA-S2: the write whose slices the time bound is for. Not in FA-S0's census.
    "cold_wupd": ("KG-089", "S2", (1,), {}, None,
                  one("UPDATE fa_big SET c0 = c0 WHERE c0 = -1"),
                  ["fa_hot"], "tpl", "cold", "a walked write of a cold fa_big, matching nothing"),
    "purge_cols": ("KG-161", "S3", (1, 4), {}, prep_purge_cols,
                   one("PURGE DROPPED COLUMNS FROM fa_cols"),
                   ["fa_hot", "fa_cols"], "tpl", "all", "PURGE DROPPED COLUMNS over fa_cols"),
    "waystone_on": ("KG-197", "S3", (1, 4), {}, None, act_waystone, ["fa_hot"], "tplcat", "all",
                    f"WAYSTONE ON and OFF over a sys.patterns chain of {CAT_PATTERNS} opted rows"),
    "cat_purge": ("KG-199", "S3", (1, 4), {}, None, act_cat_purge, ["fa_hot"], "tplcat", "all",
                  f"the catalog's delete-mark purge over {CAT_TABLES} relations, 50 dropped"),
    "cabin_seed": ("KG-054", "S3", (1, 4),
                   {"cabin_optimizer": "off", "cabin_optimizer_snapshot_interval_ms": 500}, None,
                   act_cabin_seed, ["fa_hot", "fa_cols"], "tpl", "all",
                   "the Cabin controller's CREATE of a first-time column over fa_cols: no "
                   "seeded walk (KG-054's walk is an extend's, not provoked here)"),
    "assert_pending": ("KG-382", "S3", (1, 4), {"checkpoint_interval_ms": 500}, None,
                       act_assert_pending, ["fa_hot"], "tpl", "all",
                       "checkpoints spanning --reservations open assertion reservations"),
    "strict": ("KG-039", "S4", (1, 4), {"durability": "strict"}, None, act_commits, ["fa_hot", "fa_w"],
               "tpl", "all", "8 sessions' autocommit writes at strict"),
    "group": ("KG-039", "S4", (1,), {"durability": "group"}, None, act_commits, ["fa_hot", "fa_w"],
              "tpl", "all", "the same at group: the one-core reference"),
    "carve": ("KG-124 KG-125", "S4", (1, 4), {}, None, act_carve, ["fa_hot"], "tpl", "all",
              "8 sessions' autocommit one-row inserts at relaxed: the id carve"),
}

RESIDENT = {"fa_hot": "c0", "fa_big": "c0", "fa_child": "parent_id", "fa_cols": "c0", "fa_w": "c0"}


def read_meta(args, ctls):
    """`sys.meta` on every core, in core order. A control session is a
    session: the placer may have moved it since it was placed, and a read
    answered on another core would set one core's lifetime maximum beside
    another's. So each reply is checked for its core, and a session found
    moved is replaced by one placed again."""
    out = []
    for core in range(len(ctls)):
        m = meta_all(ctls[core].conn)
        if m.get("core") != core:
            ctls[core].conn.close()
            ctls[core], m = meta_on(args.port, core)
        out.append(m)
    return out


def wait_rows(ctl):
    return {r["event"]: {"count": int(r["count"]), "total_us": int(r["total_us"]),
                         "max_us": int(r["max_us"])}
            for r in query(ctl, "SELECT * FROM sys.wait_stats") if r["core"] == "NULL"}


def wait_delta(w0, w1):
    """What each wait event gained over the action. `max_us_since_start` is
    the server's lifetime maximum, not the action's (as
    `tools/dt_s0_premise.py` names it)."""
    out = {}
    for k, after in w1.items():
        before = w0.get(k, {"count": 0, "total_us": 0})
        if after["count"] != before["count"] or after["total_us"] != before["total_us"]:
            out[k] = {"count": after["count"] - before["count"],
                      "total_us": after["total_us"] - before["total_us"],
                      "max_us_since_start": after["max_us"]}
    return out


def run_cell(args, name, cores, wd, out):
    entry, stage, _cores, extra, prep, action, resident, tpl, pool, what = CELLS[name]
    tag = f"{name}-c{cores}"
    before = host_state()
    cdir = os.path.join(wd, "cell")
    shutil.rmtree(cdir, ignore_errors=True)
    os.makedirs(cdir)
    subprocess.run(["cp", "--reflink=auto", "-r", os.path.join(wd, tpl) + "/.", cdir], check=True)
    for stale in os.listdir(cdir):
        if stale.endswith((".conf", ".stderr", ".s.log")):
            os.remove(os.path.join(cdir, stale))
    pages = pages_of(cdir)
    all_frames = pages + 8192
    if prep is not None:
        proc, err, be, _ = start_server(args, cdir, "prep", 1, all_frames)
        prep(args, be)
        stop_server(proc, err, be)
    cold = pool == "cold"
    frames = max(pages // 4, 4096) if cold else all_frames + args.spare_frames
    data = os.path.join(cdir, "fa.db")
    cached0 = drop_cache(data) if cold else warm_cache(data)
    rec = {"cell": name, "entry": entry, "stage": stage, "cores": cores, "what": what,
           "conf": extra, "frames": frames, "data_pages": pages, "host_before": before,
           "cached_before": round(cached0, 4)}
    proc, err, be0, conf = start_server(args, cdir, tag, cores, frames,
                                        dict(extra, log_level="info"))
    probe = None
    dropper = None
    try:
        be0.conn.close()
        args.action_core = cores - 1
        be, _m = meta_on(args.port, args.action_core)
        for rel in resident:
            query(be, f"SELECT id FROM {rel} WHERE {RESIDENT[rel]} = -1")
        if cold:
            # A whole walk of another relation fills the quarter pool with
            # pages the cell does not read, so `fa_big` is in neither the pool
            # nor - from here on - the page cache.
            query(be, "SELECT id FROM fa_child WHERE parent_id = -1")
            drop_cache(data)
            dropper = Dropper(data, args.drop_interval_ms / 1000.0)
            dropper.start()
        ctls = [meta_on(args.port, c)[0] for c in range(cores)]
        stop_file = os.path.join(cdir, "probe.stop")
        probe_out = os.path.join(cdir, "probe.json")
        cmd = [sys.executable, os.path.abspath(__file__), "--probe", "--port", str(args.port),
               "--core", str(args.action_core), "--probe-rate", str(args.probe_rate),
               "--stop-file", stop_file, "--probe-out", probe_out]
        if args.client_cpus:
            cmd = ["taskset", "-c", args.client_cpus] + cmd
        probe = subprocess.Popen(cmd, env=dict(os.environ, KDS_CLIENT_TIMEOUT="900"))
        time.sleep(args.quiet)
        m0 = read_meta(args, ctls)
        w0 = wait_rows(ctls[0])
        t0 = time.monotonic()
        rec["action"] = action(args, be)
        t1 = time.monotonic()
        # Where the action's session is now: each autocommit statement is a
        # transaction head the placer may move it at.
        rec["action_core"] = [args.action_core, meta_all(be.conn).get("core")]
        time.sleep(1.0)
        m1 = read_meta(args, ctls)
        w1 = wait_rows(ctls[0])
        if dropper is not None:
            rec["cache_drops"] = dropper.stop()
            dropper = None
        with open(stop_file, "w"):
            pass
        probe.wait(60)
        with open(probe_out) as f:
            p = json.load(f)
        # Cut by completion: a statement due just before the action and
        # answered after it began waited through the action's hold.
        inside = [lat for due, lat in p["samples"] if due + lat >= t0 and due <= t1 + 0.2]
        quiet = [lat for due, lat in p["samples"] if due + lat < t0]
        rec.update({
            "action_s": round(t1 - t0, 6), "m0": m0, "m1": m1,
            "probe": {"core_start": p["core_start"], "core_end": p["core_end"],
                      "errors": p["errors"], "quiet": pct(quiet), "inside": pct(inside),
                      "inside_over_10ms": sum(1 for x in inside if x > 0.010)},
            "probe_rate": args.probe_rate, "waits": wait_delta(w0, w1),
            "cached_after": round(cached_fraction(data), 4), "host_after": host_state(),
        })
        be.conn.close()
        for c in ctls[1:]:
            c.conn.close()
        stop_server(proc, err, ctls[0])
        proc = None
    except (Exception, SystemExit) as e:  # noqa: BLE001 - one cell's failure is recorded
        rec["failed"] = f"{type(e).__name__}: {e}"[:400]
    finally:
        if dropper is not None:
            dropper.stop()
        if probe is not None and probe.poll() is None:
            probe.kill()
        if proc is not None:
            proc.kill()
            proc.wait()
            err.close()
    log = os.path.join(cdir, f"{tag}.s.log")
    if os.path.exists(log):
        shutil.copy(log, os.path.join(out, f"{tag}.s.log"))
    with open(os.path.join(out, f"{tag}.json"), "w") as f:
        json.dump(rec, f, indent=1)
    return rec


HOLD = ("sched_hold_out_run_longest_us", "sched_hold_in_run_longest_us")
FIELDS = (("hold", HOLD), ("fg", ("sched_foreground_longest_poll_us",)),
          ("sys", ("sched_system_longest_poll_us",)),
          ("unpolled", ("sched_longest_unpolled_us",)))


def longest(rec, keys):
    """A longest field over the action, core by core. `grown`: `(us, core)`
    for each core whose lifetime maximum moved, largest first - that much was
    held there during the action. `bound`: the largest maximum among the cores
    that did not move - nothing there was longer, and something may have been
    as long."""
    grown, bound = [], (0.0, None)
    for core, (a, b) in enumerate(zip(rec["m0"], rec["m1"])):
        after = max(b.get(k, 0) for k in keys)
        if after > max(a.get(k, 0) for k in keys):
            grown.append((after, core))
        elif bound[1] is None or after > bound[0]:
            bound = (after, core)
    return sorted(grown, reverse=True), bound


def delta(rec, key):
    return int(sum(b.get(key, 0) - a.get(key, 0) for a, b in zip(rec["m0"], rec["m1"])))


def flags(rec):
    """What makes a cell's figures not the action's: a statement that did
    nothing, a probe or an action session that left the action's core."""
    out = []
    a = rec.get("action", {})
    if a.get("refused"):
        out.append("REFUSED")
    if a.get("errors"):
        out.append(f"ERR {a['errors']}")
    if a.get("built") is False:
        out.append("NOT BUILT")
    pr = rec["probe"]
    if pr["core_start"] != pr["core_end"]:
        out.append(f"probe c{int(pr['core_start'])}->c{int(pr['core_end'])}")
    ac = rec.get("action_core", [None, None])
    if ac[0] != ac[1]:
        out.append(f"action c{ac[0]}->c{int(ac[1])}")
    return out


def line(rec):
    head = f"{rec['cell']:<15} c{rec['cores']}"
    if "failed" in rec:
        return f"{head} FAILED {rec['failed'][:160]}"

    def show(keys):
        grown, bound = longest(rec, keys)
        parts = [f"{us / 1000:.2f}@c{core}" for us, core in grown[:2]]
        # The bound is printed where it says more than what grew: a core that
        # did not move may have been held up to its own maximum.
        if bound[1] is not None and (not grown or bound[0] > grown[0][0]):
            parts.append(f"<={bound[0] / 1000:.2f}@c{bound[1]}")
        return " ".join(parts) + " ms"
    over = delta(rec, "sched_hold_out_run_over_10ms") + delta(rec, "sched_hold_in_run_over_10ms")
    p = rec["probe"]["inside"]
    probe = (f"p99 {p['p99_us'] / 1000:.2f} ms max {p['max_us'] / 1000:.2f} ms n {p['n']}"
             if p else "n/a")
    text = (f"{head} {rec['action_s']:>9.3f} s  " +
            "  ".join(f"{label} {show(keys)}" for label, keys in FIELDS) +
            f"  over10 {over}  probe {probe}")
    marks = flags(rec)
    return text + ("  [" + ", ".join(marks) + "]" if marks else "")


def main():
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bin")
    p.add_argument("--port", type=int)
    p.add_argument("--workdir")
    p.add_argument("--out")
    p.add_argument("--cells", default=",".join(CELLS))
    p.add_argument("--cores", default="1,4")
    p.add_argument("--rows", type=int, default=400_000)
    p.add_argument("--load-batch", type=int, default=500)
    p.add_argument("--load-frames", type=int, default=131072)
    p.add_argument("--spare-frames", type=int, default=65536,
                   help="frames above the volume's pages in a resident cell, for what it writes")
    p.add_argument("--insert-rows", type=int, default=1024,
                   help="rows of the ins_values cell; 1,024 is max_insert_rows' default")
    p.add_argument("--reservations", type=int, default=20_000)
    p.add_argument("--load-seconds", type=float, default=5.0,
                   help="how long a cell of many sessions (strict, group, carve, cold_upd) runs")
    p.add_argument("--cabin-wait", type=float, default=40.0)
    p.add_argument("--quiet", type=float, default=2.0)
    p.add_argument("--probe-rate", type=float, default=200.0,
                   help="the probe's statements a second: 5 ms apart, so a backlog of its own "
                        "forms only behind a wait past half the bar")
    p.add_argument("--drop-interval-ms", type=float, default=50.0,
                   help="how often a cold cell's page cache is dropped")
    p.add_argument("--server-cpu", default="1")
    p.add_argument("--server-cpus4", default="0,1,2,3")
    p.add_argument("--client-cpus", default="6,7")
    p.add_argument("--reload", action="store_true", help="load the templates again")
    p.add_argument("--resume", action="store_true",
                   help="skip every cell whose record is already in --out")
    p.add_argument("--list", action="store_true")
    # the probe's own
    p.add_argument("--probe", action="store_true")
    p.add_argument("--core", type=int, default=0)
    p.add_argument("--stop-file")
    p.add_argument("--probe-out")
    args = p.parse_args()
    if args.list:
        for name, c in CELLS.items():
            print(f"{name:<15} {c[1]:<3} {c[0]:<14} cores {c[2]}  {c[9]}")
        return 0
    if args.probe:
        probe_main(args)
        return 0
    for need in ("bin", "port", "workdir", "out"):
        if getattr(args, need) is None:
            p.error(f"--{need} is required")
    os.environ.setdefault("KDS_CLIENT_TIMEOUT", "900")
    wd = os.path.abspath(args.workdir)
    out = os.path.abspath(args.out)
    os.makedirs(wd, exist_ok=True)
    os.makedirs(out, exist_ok=True)
    cells = [c for c in args.cells.split(",") if c]
    for c in cells:
        if c not in CELLS:
            p.error(f"no cell {c!r}")
    run = {"argv": sys.argv[1:], "device": data_device(wd), "started": time.time()}
    tpl = os.path.join(wd, "tpl")
    if args.reload or not os.path.exists(os.path.join(tpl, "fa.db")):
        shutil.rmtree(tpl, ignore_errors=True)
        os.makedirs(tpl)
        run["template"] = load_template(args, tpl)
        print(json.dumps(run["template"]), flush=True)
    tplcat = os.path.join(wd, "tplcat")
    if any(CELLS[c][7] == "tplcat" for c in cells) and \
            (args.reload or not os.path.exists(os.path.join(tplcat, "fa.db"))):
        shutil.rmtree(tplcat, ignore_errors=True)
        subprocess.run(["cp", "--reflink=auto", "-r", tpl, tplcat], check=True)
        run["catalog"] = grow_catalog(args, tplcat)
        print(json.dumps(run["catalog"]), flush=True)
    run["probe_device"] = probe_device(os.path.join(tpl, "fa.db"), 500, 3)
    progress = os.path.join(out, "progress.txt")
    lines = []
    for name in cells:
        for cores in (int(c) for c in args.cores.split(",")):
            if cores not in CELLS[name][2]:
                continue
            done = os.path.join(out, f"{name}-c{cores}.json")
            if args.resume and os.path.exists(done):
                # A run found orphaned is started again with --resume: a cell
                # whose record is whole is not measured twice, and one that
                # failed is.
                with open(done) as f:
                    old = json.load(f)
                if "failed" not in old:
                    lines.append(line(old))
                    continue
            rec = run_cell(args, name, cores, wd, out)
            lines.append(line(rec))
            print(lines[-1], flush=True)
            # The watchdog reads this file: a line a cell, with its time.
            with open(progress, "a") as f:
                f.write(f"{time.strftime('%H:%M:%S')} {lines[-1]}\n")
    run["finished"] = time.time()
    run["lines"] = lines
    with open(os.path.join(out, "run.json"), "w") as f:
        json.dump(run, f, indent=1)
    with open(progress, "a") as f:
        f.write(f"{time.strftime('%H:%M:%S')} DONE\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
