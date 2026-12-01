#!/usr/bin/env python3
"""FM-S0's re-measurement: the cells FM's entries name, at one commit, against a same-bytes null.

`instructions/v3.2.0/workorder-fm-costs-never-located.md` section 4 (FM-S0).
The host has no counters (no `perf`, no PMU device, no valgrind), so nothing here
attributes a cost to a function: a cell either shows a figure above the null band
or it does not. Two servers run the same binary from two files - A and C, C a
byte copy of A - one core each (`cores = 1`), reactors pinned to two CPUs that
swap every round; the arm order alternates. C - A is the rig's null (FM-R3).

Per-statement cells (server CPU us a statement, `/proc/<pid>/task/*/schedstat`; and the
statement's own `sys.statement_stats` `cpu_us` and `compile_us` a call):
    point      SELECT * FROM t WHERE id = <k>                 btree, N rows
    insert1    INSERT INTO t (v, w, g) VALUES (...)            btree, issued key
    hinsert1   the same INSERT into a HEAP twin                KG-395
    update1    UPDATE t SET w = <x> WHERE id = <k>             point write
Per-row cells (server CPU ns a row, one statement over N rows):
    reject     SELECT * FROM t WHERE w < 0                     every row rejected (KG-001, KG-119)
    count      SELECT COUNT(*) FROM t                          the native fold (EH)
    group      SELECT g, COUNT(*) FROM t GROUP BY g            a grouped fold (KG-008)
    fwd        SELECT * FROM t ORDER BY id LIMIT N/2           forward ordered walk
    rev        SELECT * FROM t ORDER BY id DESC LIMIT N/2      reverse walk across leaves (KG-346)
    fwdf       SELECT * FROM t WHERE w < 0 ORDER BY id LIMIT 10        every leaf walked, no row kept
    revf       the same, ORDER BY id DESC: the reverse walk's per-leaf cost (KG-346)
    updall     UPDATE t SET w = w + 1                          every-row UPDATE (KG-123, KG-140)
`analyze_walk`: `fwdf` and `revf` interleaved under `ANALYZE`, its DB time (KG-346).
Restart cell (`join_restart`, server CPU us a join, KG-207): two relations loaded in the
run, a join timed, the same server restarted on the same file, the join timed again.
Build cell (server CPU ns of one CREATE UNIQUE INDEX over a varchar column, KG-167, KG-441):
    uniq_shared / uniq_distinct at two sizes: values sharing a 40-byte prefix, or not.

The last round of each cell runs on a third server with `ash_interval_ms = 100`
(bench/README.md, "The last run of a repeated cell collects its waits") and keeps
its `sys.ash` and `sys.wait_stats` reads.

    fm_s0.py --bin A --workdir D --out OUT.json [--heartbeat F]
"""
import argparse, collections, hashlib, json, os, random, re, shutil, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dk_close  # noqa: E402
from dk_close import cpu_ns, pin, lat_summary, host_state  # noqa: E402

ARMS = ["A", "C"]


class Server(dk_close.Server):
    """dk_close's server at `cores = 1` on one CPU, with a connection kept open."""

    def __init__(self, binary, workdir, tag, port, cpu, ash=False):
        super().__init__(binary, workdir, tag, port, 1, [cpu],
                         extra_conf="ash_interval_ms = 100\n" if ash else "")
        self.c = self.conn()

    def stop(self):
        self.c.close()
        super().stop()


def settle(pid, quiet_ns=15_000_000, step=0.1, limit=5.0):
    """Wait until the server's CPU stops moving - the preload's log flush, a
    checkpoint or the last DROP's reclaim - so none of it lands in the window.
    Every call that gives up at `limit` is counted in UNSETTLED."""
    deadline = time.time() + limit
    last = cpu_ns(pid)
    while time.time() < deadline:
        time.sleep(step)
        now = cpu_ns(pid)
        if now - last < quiet_ns:
            return
        last = now
    UNSETTLED[0] += 1


UNSETTLED = [0]


def load(c, table, n, seed):
    rng = random.Random(seed)
    rows = [(2 * (i + 1), rng.randrange(1, 4 * n), i, i % 10) for i in range(n)]
    for i in range(0, n, 500):
        c.execute(f"INSERT INTO {table} VALUES " + ",".join("(%d,%d,%d,%d)" % r for r in rows[i:i + 500]))


def prepare(c, cell, table, n, seed):
    """Create and preload a relation (untimed); return the timed statements."""
    rng = random.Random(seed)
    kind = "HEAP" if cell == "hinsert1" else "BTREE"
    pk = " PRIMARY KEY" if kind == "HEAP" else ""
    c.execute(f"CREATE TABLE {table} (id int64{pk}, v int64, w int64, g int64) {kind}")
    load(c, table, n, seed)
    if cell == "point":
        return [f"SELECT * FROM {table} WHERE id = {2 * rng.randrange(1, n + 1)}" for _ in range(K_POINT)]
    if cell in ("insert1", "hinsert1"):
        return [f"INSERT INTO {table} (v, w, g) VALUES ({i}, {i}, 0)" for i in range(K)]
    if cell == "update1":
        return [f"UPDATE {table} SET w = {i} WHERE id = {2 * rng.randrange(1, n + 1)}" for i in range(K)]
    one = {"reject": f"SELECT * FROM {table} WHERE w < 0",
           "count": f"SELECT COUNT(*) FROM {table}",
           "group": f"SELECT g, COUNT(*) FROM {table} GROUP BY g",
           "fwd": f"SELECT * FROM {table} ORDER BY id LIMIT {n // 2}",
           "rev": f"SELECT * FROM {table} ORDER BY id DESC LIMIT {n // 2}",
           "fwdf": f"SELECT * FROM {table} WHERE w < 0 ORDER BY id LIMIT 10",
           "revf": f"SELECT * FROM {table} WHERE w < 0 ORDER BY id DESC LIMIT 10",
           "updall": f"UPDATE {table} SET w = w + 1"}[cell]
    return [one] * 3


def prepare_uniq(c, cell, table, n, seed):
    rng = random.Random(seed)
    c.execute(f"CREATE TABLE {table} (id int64, s varchar(64)) BTREE")
    pre = "p" * 40 if cell == "uniq_shared" else ""
    vals = [f"{pre}{rng.getrandbits(40):012x}{i:08d}" if pre else f"{i:08d}{rng.getrandbits(40):012x}"
            for i in range(n)]
    for i in range(0, n, 500):
        c.execute(f"INSERT INTO {table} VALUES "
                  + ",".join("(%d,'%s')" % (j + 1, vals[j]) for j in range(i, min(n, i + 500))))
    return [f"CREATE UNIQUE INDEX {table}_u ON {table} (s)"]


def run_block(srv, stm):
    lats = []
    t0 = cpu_ns(srv.proc.pid)
    w0 = time.perf_counter()
    for q in stm:
        t = time.perf_counter()
        srv.c.execute(q)
        lats.append(time.perf_counter() - t)
    return cpu_ns(srv.proc.pid) - t0, time.perf_counter() - w0, lats


def restart(srv):
    """Stop a server and start it again on the same data file and log (KG-207)."""
    srv.c.close()
    srv.proc.terminate()
    srv.proc.wait(60)
    conf = os.path.join(srv.dir, "dk.conf")
    srv.proc = subprocess.Popen([srv.proc.args[0], "--config", conf], stdout=srv.err,
                                stderr=subprocess.STDOUT)
    deadline = time.time() + 120
    while True:
        try:
            srv.c = srv.conn()
            return
        except OSError:
            if time.time() > deadline or srv.proc.poll() is not None:
                raise SystemExit("server did not come back after a restart")
            time.sleep(0.1)


def join_restart(a, srv, cpus, beat):
    """KG-207: one join, run on relations loaded in this run, then after a
    restart of the same server on the same file; warm once before each block."""
    q = "SELECT COUNT(*) FROM ja JOIN jb ON ja.v = jb.id"
    res = {x: {"loaded": [], "restarted": []} for x in ARMS}
    for r in range(a.rounds):
        order = ARMS if r % 2 == 0 else ARMS[::-1]
        for x in order:
            c = srv[x].c
            # both phases of a round on one CPU, so the ratio is not a CPU swap
            cpu = cpus[(ARMS.index(x) + r) % 2]
            pin(srv[x].proc.pid, cpu)
            for t in ("ja", "jb"):
                c.execute(f"CREATE TABLE {t} (id int64, v int64, w int64, g int64) BTREE")
                load(c, t, a.n, 100 + r)
            for phase in ("loaded", "restarted"):
                if phase == "restarted":
                    restart(srv[x])
                    pin(srv[x].proc.pid, cpu)
                srv[x].c.execute(q)
                settle(srv[x].proc.pid)
                cpu, _, _ = run_block(srv[x], [q] * a.k_join)
                res[x][phase].append(cpu / a.k_join / 1000.0)
            for t in ("ja", "jb"):
                srv[x].c.execute(f"DROP TABLE {t}")
        beat(f"join_restart round {r}")
    return {"unit": "us/stmt", "query": q, "rows": a.n, "rounds": a.rounds, "res": res}


def analyze_walk(a, srv, cpus, beat):
    """KG-346 by the engine's own clock: `ANALYZE`'s DB time of the forward and
    the reverse filtered walk (`fwdf`, `revf`), interleaved on each arm, so the
    rows' delivery and the client are outside the figure."""
    res = {x: {"fwdf": [], "revf": []} for x in ARMS}
    plan = {}
    for x in ARMS:
        c = srv[x].c
        c.execute("CREATE TABLE tw (id int64, v int64, w int64, g int64) BTREE")
        load(c, "tw", a.n_row, 31)
        settle(srv[x].proc.pid)
        for r in range(a.k_analyze):
            pair = [("fwdf", "ASC"), ("revf", "DESC")]
            for cell, d in (pair if r % 2 else pair[::-1]):
                fields, rows, _, _ = c.execute(
                    f"ANALYZE SELECT * FROM tw WHERE w < 0 ORDER BY id {d} LIMIT 10")
                text = " ".join(kwp.render_value(fields[0], row[0]) for row in rows)
                m = re.search(r"DB time ([0-9.]+) ms", text)
                if not m:
                    raise SystemExit(f"analyze_walk: no DB time in {text!r}")
                res[x][cell].append(float(m.group(1)))
                plan[cell] = text
        c.execute("DROP TABLE tw")
        beat(f"analyze_walk {x}")
    return {"unit": "ms DB time a statement", "rows": a.n_row, "res": res, "analyze_last": plan}


def shapes(c):
    """`sys.statement_stats` keyed by shape: (calls, cpu_us, compile_us, log_bytes)."""
    rows = read_view(c, "SELECT fetch_id, relations, kind, calls, cpu_us, compile_us, log_bytes "
                        "FROM sys.statement_stats")
    num = lambda v: None if v == "NULL" else int(v)  # noqa: E731
    return {(f, rel, k): tuple(num(v) for v in rest) for f, rel, k, *rest in rows}


def shape_cost(c, before, table, calls, kind=None):
    """The timed block's own shape - on `table`, of `kind` if given, its calls
    grown by exactly `calls` since `before` (a `shapes()` read) - as `cpu_us`,
    `compile_us` and `log_bytes` a call of the block. `cpu_us` is ON_CPU by the
    engine's monotonic clock (a poll's wall time less its waits), not thread
    CPU: it leaves out the idle burn between statements, not a preemption inside
    one. A shape the preload shares (a named INSERT's VALUES) is read by delta."""
    for key, now in shapes(c).items():
        if key[1] != f"public.{table}" or kind not in (None, key[2]):
            continue
        was = before.get(key, (0, 0, 0, 0))
        if now[0] - was[0] == calls:
            return tuple(None if v is None else (v - (w or 0)) / calls for v, w in zip(now[1:], was[1:]))
    raise SystemExit(f"no statement_stats shape on {table} grew by {calls} calls ({kind})")


def paired(a, srv, cpus, beat, name, setup, blocks):
    """Two or more statement shapes on one server, interleaved in every round
    (the shape order reversed every other round), each its own block of
    statements, read by its own `sys.statement_stats` row: `setup(c, r)` makes
    the round's relations, `blocks` is [(label, table, kind, make(r) -> stmts)]."""
    res = {x: {lab: {"cpu_us": [], "log_bytes": []} for lab, *_ in blocks} for x in ARMS}
    for r in range(a.rounds):
        # both arms before either runs, as main() does: pinning one at a time
        # leaves the idle arm on the timed arm's CPU, its idle burn inside the block
        for i, x in enumerate(ARMS):
            pin(srv[x].proc.pid, cpus[(i + r) % 2])
        for x in (ARMS if r % 2 == 0 else ARMS[::-1]):
            c = srv[x].c
            tables = setup(c, r)
            for lab, table, kind, make in (blocks if r % 2 == 0 else blocks[::-1]):
                stm = make(r)
                settle(srv[x].proc.pid)
                before = shapes(c)
                run_block(srv[x], stm)
                cpu_us, _, log_bytes = shape_cost(c, before, f"{table}_{r}", len(stm), kind)
                res[x][lab]["cpu_us"].append(cpu_us)
                res[x][lab]["log_bytes"].append(log_bytes)
            for t in tables:
                c.execute(f"DROP TABLE {t}")
        beat(f"{name} round {r}")
    return {"unit": "cpu_us a call (sys.statement_stats)", "rounds": a.rounds, "res": res}


def heap_twin(a, srv, cpus, beat):
    """KG-395 on DN's own twin: `tb` BTREE and `th` HEAP with `id` its PRIMARY
    KEY, each with an index on `v`, the same rows; named-key INSERTs, a key read
    and an UPDATE by key, the two relations interleaved on one server."""
    n, k = a.n_twin, a.k

    def setup(c, r):
        rng = random.Random(500 + r)
        vs = rng.sample(range(1, 10 * n), n)
        for t, kind in ((f"tb_{r}", "BTREE"), (f"th_{r}", "HEAP")):
            pk = " PRIMARY KEY" if kind == "HEAP" else ""
            c.execute(f"CREATE TABLE {t} (id int64{pk}, v int64, w int64) {kind}")
            for i in range(0, n, 500):
                c.execute(f"INSERT INTO {t} VALUES " + ",".join(
                    "(%d,%d,%d)" % (j + 1, vs[j], (j + 1) % 97) for j in range(i, min(n, i + 500))))
            c.execute(f"CREATE INDEX ix_{t} ON {t} (v)")
        return [f"tb_{r}", f"th_{r}"]

    def ins(t):
        return lambda r: [f"INSERT INTO {t}_{r} VALUES ({n + 1 + i}, {10 * n + i}, {i % 97})" for i in range(k)]

    def key(t, q):
        return lambda r: [q.format(t=f"{t}_{r}", i=i, id=1 + (i * 7919) % n) for i in range(k)]

    blocks = []
    for t in ("tb", "th"):
        blocks += [(f"{t}_ins", t, "INSERT", ins(t)),
                   (f"{t}_read", t, "SELECT", key(t, "SELECT * FROM {t} WHERE id = {id}")),
                   (f"{t}_upd", t, "UPDATE", key(t, "UPDATE {t} SET w = {i} WHERE id = {id}"))]
    return paired(a, srv, cpus, beat, "heap_twin", setup, blocks)


def walk_nomatch(a, srv, cpus, beat):
    """KG-090's second item: a walked UPDATE that matches no row, against the
    SELECT walk of the same WHERE; its cpu_us and log_bytes a call."""
    def setup(c, r):
        c.execute(f"CREATE TABLE tn_{r} (id int64, v int64, w int64, g int64) BTREE")
        load(c, f"tn_{r}", a.n_row, 600 + r)
        return [f"tn_{r}"]
    return paired(a, srv, cpus, beat, "walk_nomatch", setup, [
        ("select", "tn", "SELECT", lambda r: [f"SELECT * FROM tn_{r} WHERE w < 0"] * 3),
        ("update", "tn", "UPDATE", lambda r: [f"UPDATE tn_{r} SET g = 1 WHERE w < 0"] * 3)])


def onconflict(a, srv, cpus, beat):
    """KG-175: an INSERT ... ON CONFLICT (id) DO UPDATE on existing keys, against
    the point UPDATE writing the same rows."""
    n, k = a.n, a.k

    def setup(c, r):
        c.execute(f"CREATE TABLE tc_{r} (id int64, v int64, w int64, g int64) BTREE")
        load(c, f"tc_{r}", n, 700 + r)
        return [f"tc_{r}"]
    ids = [2 * (1 + (i * 7919) % n) for i in range(k)]
    return paired(a, srv, cpus, beat, "onconflict", setup, [
        ("upsert", "tc", "INSERT", lambda r: [
            f"INSERT INTO tc_{r} VALUES ({x}, 0, {i}, 0) ON CONFLICT (id) DO UPDATE SET w = {i}"
            for i, x in enumerate(ids)]),
        ("update", "tc", "UPDATE", lambda r: [
            f"UPDATE tc_{r} SET w = {i} WHERE id = {x}" for i, x in enumerate(ids)])])


def ukey_race(a, srv, cpus, beat):
    """KG-442: at `cores = 2`, two sessions race one unique key - each adds 1 to
    the same row by its unique column, and each inserts the same new unique value
    - and the answers are checked: every committed increment is in the row, and
    exactly one insert of each value stands."""
    import threading
    if a.k_race >= 1000:  # a round's values of `u` are 1000 * (rnd + 1) + i
        raise SystemExit("--k-race must be below 1000")
    s = dk_close.Server(a.bin, a.workdir, "race", 15781, 2, cpus)
    out = {}
    try:
        c = s.conn()
        c.execute("CREATE TABLE ur (id int64, u int64, w int64) BTREE")
        c.execute("INSERT INTO ur VALUES (1, 1, 0)")
        c.execute("CREATE UNIQUE INDEX ur_u ON ur (u)")
        for rnd in range(a.rounds):
            tally = [collections.Counter(), collections.Counter()]

            def worker(j):
                cc = s.conn()
                for i in range(a.k_race):
                    for q in ("UPDATE ur SET w = w + 1 WHERE u = 1",
                              f"INSERT INTO ur VALUES ({10 ** 6 * (rnd + 1) + i * 2 + j}, {1000 * (rnd + 1) + i}, 0)"):
                        try:
                            _, _, _, n = cc.execute(q)
                            tally[j]["ok_" + q.split()[0] + ("" if n else "_0rows")] += 1
                        except kwp.KwpError as e:
                            tally[j][q.split()[0] + " " + str(e.code)] += 1
                cc.close()
            th = [threading.Thread(target=worker, args=(j,)) for j in (0, 1)]
            [t.start() for t in th]
            [t.join() for t in th]
            total = tally[0] + tally[1]
            f, rows, _, _ = c.execute("SELECT w FROM ur WHERE u = 1")
            w = int(kwp.render_value(f[0], rows[0][0]))
            f, rows, _, _ = c.execute(f"SELECT COUNT(*) FROM ur WHERE u >= {1000 * (rnd + 1)} AND u < {1000 * (rnd + 2)}")
            inserted = int(kwp.render_value(f[0], rows[0][0]))
            out[rnd] = {"tally": dict(total), "w_after": w, "inserted_rows": inserted}
            beat(f"ukey_race round {rnd}")
    finally:
        s.stop()
    return {"k_race": a.k_race, "rounds": out}


def str_key(a, srv, cpus, beat):
    """KG-441: a btree whose primary key is one varchar column (the hashed key
    form), its keys sharing a 40-byte prefix (`ts`) or not (`td`), N rows each;
    a read and an insert by the key, interleaved."""
    n, k = a.n_str, a.k

    def key(t, i):
        return ("p" * 40 + f"{i:08d}") if t == "ts" else f"{i:08d}" + "p" * 40

    def setup(c, r):
        for t in ("ts", "td"):
            c.execute(f"CREATE TABLE {t}_{r} (k varchar(64) PRIMARY KEY, w int64) BTREE")
            for i in range(0, n, 500):
                c.execute(f"INSERT INTO {t}_{r} VALUES " + ",".join(
                    "('%s',%d)" % (key(t, j), j) for j in range(i, min(n, i + 500))))
        return [f"ts_{r}", f"td_{r}"]

    blocks = []
    for t in ("ts", "td"):
        blocks += [(f"{t}_read", t, "SELECT", lambda r, t=t: [
                       f"SELECT * FROM {t}_{r} WHERE k = '{key(t, (i * 7919) % n)}'" for i in range(k)]),
                   (f"{t}_ins", t, "INSERT", lambda r, t=t: [
                       f"INSERT INTO {t}_{r} VALUES ('{key(t, n + i)}', {i})" for i in range(k)])]
    return paired(a, srv, cpus, beat, "str_key", setup, blocks)


def delete_key(a, srv, cpus, beat):
    """KG-321: a DELETE by the tuple key, and by a list of ten on it, on its own,
    beside the UPDATE by the same key."""
    n, k = a.n, a.k

    def setup(c, r):
        c.execute(f"CREATE TABLE tx_{r} (id int64, v int64, w int64, g int64) BTREE")
        load(c, f"tx_{r}", n, 800 + r)
        return [f"tx_{r}"]
    ids = [2 * (1 + (i * 7919) % n) for i in range(k * 7)]  # update k, delete k, lists 5k
    return paired(a, srv, cpus, beat, "delete_key", setup, [
        ("update", "tx", "UPDATE", lambda r: [f"UPDATE tx_{r} SET w = {i} WHERE id = {x}"
                                              for i, x in enumerate(ids[:k])]),
        ("delete", "tx", "DELETE", lambda r: [f"DELETE FROM tx_{r} WHERE id = {x}" for x in ids[k:2 * k]]),
        ("delete_list", "tx", "DELETE", lambda r: [
            f"DELETE FROM tx_{r} WHERE id IN ({','.join(str(x) for x in ids[2 * k + 10 * i:2 * k + 10 * i + 10])})"
            for i in range(k // 2)])])


def read_view(c, q):
    """A view's rows rendered by their declared types, or the refusal."""
    try:
        fields, rows, _, _ = c.execute(q)
    except kwp.KwpError as e:
        return f"refused {e.code} {e.message}"
    return [[kwp.render_value(f, v) for f, v in zip(fields, r)] for r in rows]


def ash_read(c):
    """`sys.ash` counted by state, event and class here (the engine refuses an
    aggregate over a catalog view), and `sys.wait_stats` as read."""
    ash = read_view(c, "SELECT state, event, class FROM sys.ash")
    if not isinstance(ash, str):
        ash = collections.Counter(" / ".join(r) for r in ash).most_common()
    return {"ash": ash, "wait_stats": read_view(c, "SELECT * FROM sys.wait_stats")}


SPECIAL = {"join_restart": join_restart, "analyze_walk": analyze_walk, "heap_twin": heap_twin,
           "walk_nomatch": walk_nomatch, "onconflict": onconflict, "ukey_race": ukey_race,
           "str_key": str_key, "delete_key": delete_key}
CELLS_STMT = ["point", "insert1", "hinsert1", "update1"]
CELLS_ROW = ["reject", "count", "group", "fwd", "rev", "fwdf", "revf", "updall"]
K, K_POINT = 400, 2000


def main():
    global K, K_POINT
    p = argparse.ArgumentParser()
    p.add_argument("--bin", required=True)
    p.add_argument("--workdir", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--rounds", type=int, default=6)
    p.add_argument("--n", type=int, default=10000)
    p.add_argument("--n-row", type=int, default=50000)
    p.add_argument("--uniq-sizes", default="1000,4000")
    p.add_argument("--k", type=int, default=400)
    p.add_argument("--k-point", type=int, default=2000)
    p.add_argument("--cells", default=",".join(CELLS_STMT + CELLS_ROW + ["uniq_shared", "uniq_distinct"]))
    p.add_argument("--cpus", default="2,3")
    p.add_argument("--k-join", type=int, default=20)
    p.add_argument("--k-analyze", type=int, default=30)
    p.add_argument("--n-twin", type=int, default=1000)
    p.add_argument("--k-race", type=int, default=200)
    p.add_argument("--n-str", type=int, default=1024)
    p.add_argument("--heartbeat", default=None)
    a = p.parse_args()
    K, K_POINT = a.k, a.k_point
    cpus = [int(x) for x in a.cpus.split(",")]
    os.makedirs(a.workdir, exist_ok=True)
    copy = os.path.join(a.workdir, "kds_server_C")
    shutil.copyfile(a.bin, copy)
    os.chmod(copy, 0o755)
    binary = {"A": a.bin, "C": copy}

    def beat(msg):
        if a.heartbeat:
            with open(a.heartbeat, "w") as f:
                f.write(f"{time.time():.0f} {msg}\n")

    srv = {x: Server(binary[x], a.workdir, f"s{x}", 15771 + i, cpus[i]) for i, x in enumerate(ARMS)}
    out = {"argv": sys.argv, "host_start": host_state(),
           "sha256": {k: hashlib.sha256(open(v, "rb").read()).hexdigest() for k, v in binary.items()},
           "cells": {}}
    try:
        for cell in a.cells.split(","):
            if cell in SPECIAL:
                out["cells"][cell] = SPECIAL[cell](a, srv, cpus, beat)
                with open(a.out, "w") as f:
                    json.dump(out, f, indent=1)
                continue
            sizes = ([int(x) for x in a.uniq_sizes.split(",")] if cell.startswith("uniq")
                     else [a.n_row if cell in CELLS_ROW else a.n])
            for n in sizes:
                res = {x: {"cpu": [], "wall": [], "stmt_cpu": [], "stmt_compile": []} for x in ARMS}
                lat = {x: [] for x in ARMS}
                for r in range(a.rounds):
                    order = ARMS if r % 2 == 0 else ARMS[::-1]
                    for i, x in enumerate(ARMS):
                        pin(srv[x].proc.pid, cpus[(i + r) % 2])
                    for x in order:
                        t = f"t_{cell}_{n}_{r}"
                        prep = prepare_uniq if cell.startswith("uniq") else prepare
                        stm = prep(srv[x].c, cell, t, n, 7000 + r)
                        settle(srv[x].proc.pid)
                        before = shapes(srv[x].c) if cell in CELLS_STMT else None
                        cpu, wall, lats = run_block(srv[x], stm)
                        per = len(stm) if cell in CELLS_STMT else len(stm) * (n if cell in CELLS_ROW else 1)
                        res[x]["cpu"].append(cpu / per / (1000.0 if cell in CELLS_STMT else 1.0))
                        res[x]["wall"].append(wall * 1000.0)
                        lat[x].extend(lats)
                        if cell in CELLS_STMT:
                            cpu_us, compile_us, _ = shape_cost(srv[x].c, before, t, len(stm))
                            res[x]["stmt_cpu"].append(cpu_us)
                            res[x]["stmt_compile"].append(compile_us)
                        srv[x].c.execute(f"DROP TABLE {t}")
                    beat(f"{cell} n={n} round {r}")
                # the last run: one more block on a server sampling ASH at 10 Hz
                ash_srv = Server(a.bin, a.workdir, "sash", 15779, cpus[0], ash=True)
                try:
                    prep = prepare_uniq if cell.startswith("uniq") else prepare
                    stm = prep(ash_srv.c, cell, "t_ash", n, 7999)
                    settle(ash_srv.proc.pid)
                    before = read_view(ash_srv.c, "SELECT * FROM sys.wait_stats")
                    w0 = time.time()
                    run_block(ash_srv, stm)
                    ash = {"window_s": round(time.time() - w0, 3), **ash_read(ash_srv.c),
                           "wait_stats_before": before}
                finally:
                    ash_srv.stop()
                out["cells"][f"{cell}/{n}"] = {
                    "unit": "us/stmt" if cell in CELLS_STMT else ("ns/row" if cell in CELLS_ROW else "ns/build"),
                    "rounds": a.rounds, "host_after": host_state(), "res": res,
                    "lat": {x: lat_summary(lat[x]) for x in ARMS}, "ash_last_run": ash}
                with open(a.out, "w") as f:
                    json.dump(out, f, indent=1)
    finally:
        for s in srv.values():
            s.stop()
    out["host_end"] = host_state()
    out["unsettled_blocks"] = UNSETTLED[0]
    with open(a.out, "w") as f:
        json.dump(out, f, indent=1)
    beat("done")


if __name__ == "__main__":
    main()
