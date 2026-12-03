#!/usr/bin/env python3
"""GD-S0's census driver: heap allocations a resident statement makes, by site.

`instructions/v3.6.0/workorder-gd-coroutine-frame-cost.md` (GD-S0, GD-Q1, GD-Q2).
Runs `kds_alloc_census` (the server linked with `bench/gd_alloc_census.cpp`)
and, per shape: creates and preloads the shape's relation, runs a warm-up of
the same statements, opens a counting window (`reset`), runs K statements
over KWP, and closes the window (`dump`). An idle window of the same kind
with no statement in it gives what the server allocates on its own.

    run     --bin B --workdir D --out RAW.json [--cores 1,4] [--k 1000]
    report  --bin B --raw RAW.json --out TABLES.md [--json SITES.json]
    cpu     --bin SERVER --workdir D --out CPU.json [--k 20000] [--rounds 5]
    frames  --bin B --out FRAMES.json
    share   --sites SITES.json --cpu CPU.json --replay ALLOCREPLAY --out SHARE.md

`share` sets a statement's allocations against its server CPU: the sizes the
census counted for one statement at `cores = 1` are replayed against the
host allocator (`allocreplay`: allocate all, free in reverse, in a loop) and
the time is divided by `cpu`'s figure. A floor, not a sample: see the replay's
own header.

`frames` lists every coroutine in a binary (an ELF symbol with a `.resume`
sibling) with its frame size, read from the ramp's disassembly: the constant
in `w0`/`x0` at the ramp's first call of `operator new(unsigned long)`.

`cpu` runs a server binary (the plain `kds_server`, not the census one) at
`cores = 1` and reads its on-CPU time per statement for a few shapes
(`/proc/<pid>/task/*/schedstat`, every thread, as `dk_close.py` does): the
denominator the allocator's share is set against.

Shapes (GD-Q2): DK's M1 five (`tools/dk_close.py`'s statements, by import)
at each of `--sizes`; `named_point` (a named statement, PARSE once, then
BIND/EXECUTE - the kept chain); `join_point` (a three-relation point join by
primary key, EU's `read-join-point` in shape); `range201` (201 rows by a key
range); `update1_group` (the M1 update on a `durability = group` server).

At `cores = 1` one connection; above it `--sessions-per-core` connections a
core, each on a thread, K statements each.

`report` symbolises every stack with `llvm-symbolizer`, names the ELF symbol
each caller lies in with `llvm-nm`, and classes a site a **coroutine frame**
when `operator new` is called by a coroutine's ramp itself (the innermost
function at the call, inlined or not, is a coroutine - an ELF symbol with a
`.resume` sibling - and not a library function inlined into one) for that
coroutine's frame size. Line tables name an inlined function unqualified, so
a function that shares a coroutine's short name and calls `operator new`
directly for exactly its frame size would be taken for it; a coroutine whose
frame size could not be read is recognised only where its ramp is out of
line. From GD-S3's commit on a ramp reaches its frame through the promise's
`operator new` (`coro.hpp`) and `sched::AllocateCoroFrame`, and a frame is
recognised by that `operator new` instead; its size is then not read from
the ramp. In a binary built with `KDS_CORO_FRAME_CACHE` only a miss reaches
`operator new`: such a site is a frame labelled `[cache miss, block]`, its
size the class's block and not the frame's, "frames not freed in the window"
are then blocks the cache keeps, and **a recycled frame is no allocation and
is not in the census** - nor is its free, so the census says nothing of
which thread freed a recycled frame. `share`'s frame columns are not to be
read on such a binary. A frame site is listed however rare.
"""
import argparse, bisect, collections, hashlib, itertools, json, os, random, re, shutil
import subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dk_close  # noqa: E402

M1 = ["point", "insert1", "named", "ixinsert", "update1"]


class Server:
    def __init__(self, binary, workdir, tag, port, cores, durability, census=True):
        self.dir = os.path.join(workdir, tag)
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.port = port
        self.fifo = os.path.join(self.dir, "census.fifo")
        os.mkfifo(self.fifo)
        conf = os.path.join(self.dir, "gd.conf")
        with open(conf, "w") as f:
            f.write(f"data_file = {self.dir}/gd.db\nport = {port}\ncores = {cores}\n"
                    f"durability = {durability}\nbuffer_pool_frames = 65536\n"
                    f"log_file = gd.log\nlog_dir = {self.dir}\nlog_level = warn\n")
        self.err = open(os.path.join(self.dir, "gd.stderr"), "w")
        env = dict(os.environ)
        if census:
            env["KDS_ALLOC_CENSUS_FIFO"] = self.fifo
        self.proc = subprocess.Popen([binary, "--config", conf], stdout=self.err,
                                     stderr=subprocess.STDOUT, env=env)
        deadline = time.time() + 30
        while True:
            try:
                kwp.Connection("127.0.0.1", port, timeout=300).close()
                break
            except OSError:
                if time.time() > deadline or self.proc.poll() is not None:
                    raise SystemExit(f"server {tag} did not listen on {port}")
                time.sleep(0.1)
        self.ctl = open(self.fifo, "w") if census else None
        self.seq = 0

    def conn(self):
        return kwp.Connection("127.0.0.1", self.port, timeout=300)

    def _wait(self, path):
        deadline = time.time() + 60
        while not os.path.exists(path):
            if time.time() > deadline or self.proc.poll() is not None:
                raise SystemExit(f"census control did not answer: {path}")
            time.sleep(0.005)

    def reset(self):
        self.seq += 1
        ack = os.path.join(self.dir, f"ack{self.seq}")
        self.ctl.write(f"reset {ack}\n")
        self.ctl.flush()
        self._wait(ack)

    def dump(self):
        self.seq += 1
        path = os.path.join(self.dir, f"dump{self.seq}")
        self.ctl.write(f"dump {path}\n")
        self.ctl.flush()
        self._wait(path)
        with open(path) as f:
            return f.read()

    def stop(self):
        if self.ctl is not None:
            self.ctl.close()
        self.proc.terminate()
        try:
            self.proc.wait(20)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.err.close()
        shutil.rmtree(self.dir, ignore_errors=True)


def make_shape(conn, shape, table, n, seed, sessions=1):
    """Creates and preloads the shape's relation(s); returns run(conn, k, salt)."""
    i64 = kwp.Connection.int64
    if shape in M1 or shape == "update1_group":
        base = "update1" if shape == "update1_group" else shape
        dk_close.prepare(conn, base, table, n, seed)

        odd = random.Random(seed).sample(range(1, 2 * n, 2), n)
        dealt = itertools.count()
        lock = threading.Lock()

        def run(c, k, salt):
            if base == "named":
                with lock:
                    keys = [odd[next(dealt)] for _ in range(k)]
                stmts = [f"INSERT INTO {table} VALUES ({x}, 0, 0)" for x in keys]
            elif base == "update1" and sessions > 1:
                # A session's own rows (ids congruent to it): two sessions on
                # one row are a write conflict, which is not this shape.
                rng = random.Random(seed + salt)
                mine = range(salt % 100 + 1, n + 1, sessions)
                stmts = [f"UPDATE {table} SET w = {i} WHERE id = {2 * rng.choice(mine)}"
                         for i in range(k)]
            else:
                stmts = dk_close.statements(base, table, n, k, seed + salt)
            for q in stmts:
                c.execute(q)
            return len(stmts)
        return run
    if shape == "named_point":
        dk_close.prepare(conn, "point", table, n, seed)

        def run(c, k, salt):
            rng = random.Random(seed + salt)
            name = f"np_{table}"
            if not getattr(c, "_gd_named", None) == name:
                c.prepare(name, f"SELECT * FROM {table} WHERE id = ?")
                c._gd_named = name
            for _ in range(k):
                c.execute_prepared(name, [i64(2 * rng.randrange(1, n + 1))])
            return k
        return run
    if shape == "range201":
        dk_close.prepare(conn, "point", table, n, seed)

        def run(c, k, salt):
            rng = random.Random(seed + salt)
            for _ in range(k):
                lo = 2 * rng.randrange(1, n - 201)
                rows = c.execute(f"SELECT * FROM {table} WHERE id >= {lo} AND id <= {lo + 400}")[1]
                if len(rows) != 201:
                    raise SystemExit(f"range201 returned {len(rows)} rows")
            return k
        return run
    if shape == "join_point":
        ex, sy, ba = f"{table}_e", f"{table}_s", f"{table}_b"
        conn.execute(f"CREATE TABLE {ex} (id int64, code int64) BTREE")
        conn.execute(f"CREATE TABLE {sy} (id int64, exchange_id int64, ticker int64) BTREE")
        conn.execute(f"CREATE TABLE {ba} (id int64, symbol_id int64, close int64) BTREE")
        n_sy = max(10, n // 10)

        def load(t, rows):
            for i in range(0, len(rows), 500):
                conn.execute(f"INSERT INTO {t} VALUES " +
                             ",".join("(" + ",".join(str(v) for v in r) + ")" for r in rows[i:i + 500]))
        load(ex, [(i, 100 + i) for i in range(1, 11)])
        load(sy, [(i, 1 + i % 10, 1000 + i) for i in range(1, n_sy + 1)])
        load(ba, [(i, 1 + i % n_sy, i) for i in range(1, n + 1)])

        def run(c, k, salt):
            rng = random.Random(seed + salt)
            for _ in range(k):
                rows = c.execute(
                    f"SELECT b.close, s.ticker, e.code FROM {ba} AS b "
                    f"JOIN {sy} AS s ON b.symbol_id = s.id "
                    f"JOIN {ex} AS e ON s.exchange_id = e.id "
                    f"WHERE b.id = {rng.randint(1, n)}")[1]
                if len(rows) != 1:
                    raise SystemExit(f"join_point returned {len(rows)} rows")
            return k
        return run
    raise ValueError(shape)


def cell(srv, shape, n, cores, sessions, k, warm, tag):
    admin = srv.conn()
    table = f"t_{tag}"
    run = make_shape(admin, shape, table, n, 7000, sessions)
    admin.close()
    conns = [srv.conn() for _ in range(sessions)]
    if shape == "named":  # each odd key is inserted once: the sessions share n of them
        warm = min(warm, n // (4 * sessions))
        k = min(k, n // sessions - warm)
    for i, c in enumerate(conns):
        run(c, warm, 100 + i)
    time.sleep(0.3)
    done = [0] * sessions
    failed = []

    def work(i):
        try:
            done[i] = run(conns[i], k, 1000 + i)
        except BaseException as e:  # a refusal ends the cell, never shortens it
            failed.append(e)
    threads = [threading.Thread(target=work, args=(i,)) for i in range(sessions)]
    srv.reset()
    t0 = time.perf_counter()
    for t in threads:
        t.start()
    for t in threads:
        t.join()
    wall = time.perf_counter() - t0
    text = srv.dump()
    for c in conns:
        c.close()
    if failed:
        raise SystemExit(f"{shape} n={n} cores={cores}: {failed[0]!r}")
    return {"shape": shape, "n": n, "cores": cores, "sessions": sessions,
            "statements": sum(done), "wall_s": round(wall, 3), "dump": text}


def idle_cell(srv, cores, seconds):
    time.sleep(0.3)
    srv.reset()
    time.sleep(seconds)
    return {"shape": "idle", "n": 0, "cores": cores, "sessions": 0, "statements": 0,
            "wall_s": seconds, "dump": srv.dump()}


def do_run(a):
    os.makedirs(a.workdir, exist_ok=True)
    cells = []
    started = time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())
    t_start = time.time()
    port = 15771
    for cores in [int(x) for x in a.cores.split(",")]:
        sessions = 1 if cores == 1 else cores * a.sessions_per_core
        for durability, shapes in (("relaxed", "main"), ("group", "group")):
            srv = Server(a.bin, a.workdir, f"c{cores}{durability}", port, cores, durability)
            port += 1
            try:
                if shapes == "main":
                    cells.append(idle_cell(srv, cores, a.idle_s))
                    for n in [int(x) for x in a.sizes.split(",")]:
                        for shape in M1 + ["named_point", "join_point", "range201"]:
                            cells.append(cell(srv, shape, n, cores, sessions, a.k, a.warm,
                                              f"{shape}_{n}"))
                            print(time.strftime("%H:%M:%S", time.gmtime()),
                                  f"cores={cores} n={n} {shape} done", flush=True)
                else:
                    n = int(a.sizes.split(",")[0])
                    cells.append(cell(srv, "update1_group", n, cores, sessions, a.k, a.warm,
                                      f"upg_{n}"))
                    print(time.strftime("%H:%M:%S", time.gmtime()),
                          f"cores={cores} update1_group done", flush=True)
            finally:
                srv.stop()
    with open(a.out, "w") as f:
        json.dump({"bin": a.bin, "sha256": hashlib.sha256(open(a.bin, "rb").read()).hexdigest(),
                   "started": started, "seconds": round(time.time() - t_start, 1),
                   "args": vars(a), "cells": cells}, f)


def do_cpu(a):
    os.makedirs(a.workdir, exist_ok=True)
    out = {"bin": a.bin, "started": time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()),
           "args": vars(a), "host_before": dk_close.host_state(), "shapes": {}}
    srv = Server(a.bin, a.workdir, "cpu", 15781, 1, "relaxed", census=False)
    try:
        for shape in a.shapes.split(","):
            per = []
            for r in range(a.rounds):
                admin = srv.conn()
                run = make_shape(admin, shape, f"t_{shape}_{r}", a.n, 7000 + r)
                run(admin, a.warm, 100)
                t0 = dk_close.cpu_ns(srv.proc.pid)
                done = run(admin, a.k, 1000)
                t1 = dk_close.cpu_ns(srv.proc.pid)
                admin.close()
                per.append(round((t1 - t0) / 1000.0 / done, 3))
            out["shapes"][shape] = {"n": a.n, "k": a.k, "server_cpu_us_per_statement": per}
            print(shape, per, flush=True)
    finally:
        srv.stop()
    out["host_after"] = dk_close.host_state()
    with open(a.out, "w") as f:
        json.dump(out, f, indent=1)


def _call_constant(binary, symbols, reg, callee):
    """Per symbol, the constants in `reg` at each call of `callee`, in order."""
    found = {}
    for i in range(0, len(symbols), 40):
        chunk = symbols[i:i + 40]
        out = subprocess.run(["llvm-objdump", "-d", "--no-show-raw-insn",
                              "--disassemble-symbols=" + ",".join(chunk), binary],
                             capture_output=True, text=True, check=True).stdout
        cur, value = None, None
        for line in out.splitlines():
            m = re.match(r"^[0-9a-f]+ <(.+)>:$", line)
            if m:
                cur, value = m.group(1), None
                continue
            if cur is None:
                continue
            code = line.split("//")[0]
            m = re.search(r"\bmov\s+[wx]%d, #(0x[0-9a-f]+|\d+)" % reg, code)
            if m:
                value = int(m.group(1), 0)
            elif re.search(r"\s(?!str|stp|stur|cmp|cmn|tst|cb)\w+\s+[wx]%d," % reg, code):
                value = None  # the register written some other way (a store or a test is not)
            if re.search(r"\bbl?\s+0x[0-9a-f]+ <%s(@plt)?>" % callee, code):
                found.setdefault(cur, []).append(value)
    return found


def frame_table(sym):
    """Frame size two ways: the ramp's `operator new(n)` where the ramp exists
    out of line, and the `.destroy` clone's last `operator delete(p, n)`."""
    have = set(sym.names)
    ramps = sorted(sym.ramp_mangled)
    news = _call_constant(sym.binary, [m for m in ramps if m in have], 0, "_Znwm")
    dels = _call_constant(sym.binary, [m + ".destroy" for m in ramps if m + ".destroy" in have],
                          1, "_ZdlPvm")
    dem = subprocess.run(["llvm-cxxfilt"], input="\n".join(ramps), capture_output=True,
                         text=True, check=True).stdout.splitlines()
    rows = []
    for m, d in zip(ramps, dem):
        by_new = (news.get(m) or [None])[0]
        by_delete = (dels.get(m + ".destroy") or [None])[-1]
        rows.append({"name": strip_args(d), "mangled": m, "ramp_out_of_line": m in have,
                     "frame_bytes_by_new": by_new, "frame_bytes_by_delete": by_delete,
                     "frame_bytes": by_new if by_new is not None else by_delete})
    rows.sort(key=lambda r: r["name"])
    return rows


def do_frames(a):
    rows = Symbols(a.bin).frames
    with open(a.out, "w") as f:
        json.dump(rows, f, indent=1)
    for r in rows:
        print(r["frame_bytes_by_new"], r["frame_bytes_by_delete"],
              "ramp" if r["ramp_out_of_line"] else "inlined", r["name"])


def do_share(a):
    sites = json.load(open(a.sites))
    cpu = json.load(open(a.cpu))
    w = ["| shape | rows | allocations replayed | of them frames | replay, a statement | "
         "frames alone | server CPU a statement (median, [min, max]) | "
         "allocator floor, share | frames' floor, share |", "|---|---|---|---|---|---|---|---|---|"]
    for shape, rec in cpu["shapes"].items():
        c = [x for x in sites["cells"] if x["cores"] == 1 and x["shape"] == shape and
             x["n"] == rec["n"]][0]
        k = c["statements"]
        # Whole counts a site, by largest remainder, so that the replay holds
        # as many allocations as the statement makes (rounded once, in all).
        per = [s["allocs"] / k for s in c["sites"]]
        whole = [int(x) for x in per]
        short = round(sum(per)) - sum(whole)
        for i in sorted(range(len(per)), key=lambda i: whole[i] - per[i])[:max(short, 0)]:
            whole[i] += 1
        every, frames = [], []
        for s, times in zip(c["sites"], whole):
            every += [s["size"]] * times
            if s["kind"] == "frame":
                frames += [s["size"]] * times

        def replay(sizes):
            runs = []
            for _ in range(5):
                out = subprocess.run([a.replay, str(a.rounds)] + [str(x) for x in sizes],
                                     capture_output=True, text=True, check=True).stdout.split()
                runs.append(float(out[out.index("ns_per_round") + 1]))
            return sorted(runs)[2]
        ns_all, ns_frames = replay(every), replay(frames)
        us = sorted(rec["server_cpu_us_per_statement"])
        med = us[len(us) // 2]
        w.append(f"| `{shape}` | {rec['n']:,} rows | {len(every)} allocations | "
                 f"{len(frames)} frames | {ns_all:,.0f} ns | {ns_frames:,.0f} ns | "
                 f"{med:.2f} us [{us[0]:.2f}, {us[-1]:.2f}] | "
                 f"{ns_all / 10 / med:.1f} % | {ns_frames / 10 / med:.1f} % |")
    with open(a.out, "w") as f:
        f.write("\n".join(w) + "\n")
    print("\n".join(w))


# ---- report ---------------------------------------------------------------

def parse_dump(text):
    threads, sites, maps, dropped = {}, [], [], 0
    for line in text.splitlines():
        p = line.split()
        if p[0] == "dropped":
            dropped = int(p[1])
        elif p[0] == "thread":
            threads[int(p[1])] = {"tid": int(p[2]), "comm": " ".join(p[3:])}
        elif p[0] == "site":
            sites.append({"thread": int(p[1]), "size": int(p[2]), "allocs": int(p[3]),
                          "frees_same": int(p[4]), "frees_other": int(p[5]),
                          "stack": [int(x, 16) for x in p[6:]]})
        elif p[0] == "map" and len(p) >= 7:
            lo, hi = (int(x, 16) for x in p[1].split("-"))
            maps.append((lo, hi, int(p[3], 16), p[6]))
    return threads, sites, maps, dropped


class Symbols:
    """ELF symbols (llvm-nm) and inlined frames (llvm-symbolizer) of one binary."""

    def __init__(self, binary):
        self.binary = binary
        out = subprocess.run(["llvm-nm", "--defined-only", "-n", binary], capture_output=True,
                             text=True, check=True).stdout
        syms = []
        for line in out.splitlines():
            p = line.split(None, 2)
            if len(p) == 3 and p[1] in "tTwW":
                syms.append((int(p[0], 16), p[2]))
        self.addrs = [s[0] for s in syms]
        self.names = [s[1] for s in syms]
        ramps = {n[:-len(".resume")] for n in self.names if n.endswith(".resume")}
        self.ramp_mangled = ramps
        every = sorted(set(self.names))
        dem = subprocess.run(["llvm-cxxfilt"], input="\n".join(every), capture_output=True,
                             text=True, check=True).stdout.splitlines()
        self.demangled = dict(zip(every, dem))
        self.cache = {}
        # Every coroutine by its unqualified name, with its frame size(s):
        # line tables name an inlined function unqualified.
        self.frames = frame_table(self)
        self.by_last = collections.defaultdict(list)
        for row in self.frames:
            self.by_last[row["name"].split("::")[-1]].append(row)

    def elf(self, vaddr):
        i = bisect.bisect_right(self.addrs, vaddr) - 1
        return self.names[i] if i >= 0 else "?"

    def resolve(self, vaddrs):
        need = sorted({v for v in vaddrs if v not in self.cache})
        for i in range(0, len(need), 2000):
            chunk = need[i:i + 2000]
            out = subprocess.run(["llvm-symbolizer", f"--obj={self.binary}", "--inlines",
                                  "--output-style=JSON"] + [hex(v) for v in chunk],
                                 capture_output=True, text=True, check=True).stdout
            for v, rec in zip(chunk, json.loads(out)):
                self.cache[v] = [(s.get("FunctionName", "?"),
                                  os.path.basename(s.get("FileName", "?")), s.get("Line", 0))
                                 for s in rec.get("Symbol", [])]


CENSUS_FILE = "gd_alloc_census.cpp"


def strip_args(name):
    """`ns::Class::Fn(args) const` -> `ns::Class::Fn`."""
    depth, out = 0, []
    for ch in name:
        if ch in "(<":
            depth += 1
        elif ch in ")>":
            depth -= 1
        elif depth == 0:
            out.append(ch)
    return "".join(out).replace(" const", "").replace("::::", "::").strip()


CORO_FRAME_MISS = "_ZN3kds5sched17AllocateCoroFrameEm"
# sched::CoroFrameCache's kHeaderBytes, kClassStepBytes and its largest block.
CORO_BLOCK_HEADER, CORO_CLASS_STEP = 16, 128
CORO_BLOCK_MAX = CORO_BLOCK_HEADER + 16 * CORO_CLASS_STEP


def classify(sym, exe_base, exe_end, stack, size):
    """Returns (kind, site label, frames) for one stack of return addresses."""
    frames = []
    for pc in stack:
        if not (exe_base <= pc < exe_end):
            frames.append({"elf": "(shared library)", "inl": [], "v": None})
            continue
        v = pc - exe_base - 1  # inside the call instruction
        frames.append({"elf": sym.elf(v), "inl": sym.cache.get(v, []), "v": v})
    # The caller of operator new: the first frame not in the census file.
    first = 0
    while first < len(frames) and (
            any(i[1] == CENSUS_FILE for i in frames[first]["inl"]) or
            frames[first]["elf"].startswith(("_Znw", "_Zna", "_ZdlPv", "_ZdaPv"))):
        first += 1
    rest = frames[first:]
    if not rest:
        return "other", "(no caller)", rest
    caller = rest[0]
    innermost = caller["inl"][0][0] if caller["inl"] else "?"
    elf = caller["elf"]
    # A frame: `operator new` called by a coroutine's ramp itself (not by a
    # library function inlined into it), for that coroutine's frame size.
    last = strip_args(innermost).split("::")[-1]
    for row in sym.by_last.get(last, []):
        out_of_line = elf == row["mangled"]
        if row["frame_bytes"] == size or (row["frame_bytes"] is None and out_of_line):
            return "frame", row["name"] + ("" if out_of_line else " [ramp inlined]"), rest
    # From GD-S3 on, a ramp reaches its frame through the promise's own
    # `operator new` (coro.hpp), which calls `sched::AllocateCoroFrame`.
    # Without KDS_CORO_FRAME_CACHE that is a tail jump to `operator new` and
    # the caller seen here is the ramp; with it, `AllocateCoroFrame` stands
    # between them and reaches `operator new` only on a miss, for the class's
    # block (the frame rounded up to 128 B, plus its 16 B header) - or, above
    # the largest class, for the frame itself. The maker is the function the
    # promise's `operator new` is inlined into: the coroutine, whether or
    # not its ramp is in turn inlined into its caller.
    through_cache = elf == CORO_FRAME_MISS
    ramp = rest[1] if through_cache and len(rest) > 1 else caller
    names = [i for i in ramp["inl"]]
    for at, (fn, file, _line) in enumerate(names):
        if fn == "operator new" and file == "coro.hpp" and at + 1 < len(names):
            maker = strip_args(names[at + 1][0])
            if not through_cache:
                return "frame", maker, rest
            is_block = size <= CORO_BLOCK_MAX and (size - CORO_BLOCK_HEADER) % CORO_CLASS_STEP == 0
            return "frame", maker + (" [cache miss, block]" if is_block
                                     else " [above the largest class]"), rest
    # Any other allocation: named by the first frame that is the engine's own.
    label = None
    for fr in rest:
        for fn, file, line in fr["inl"]:
            if fn.startswith(("kds::", "main")) or (file.endswith(".cpp") and "kds" in fn):
                label = f"{strip_args(fn)} ({file}:{line})"
                break
        if label:
            break
    if label is None:
        d = sym.demangled.get(elf, elf)
        label = strip_args(d)
    lib = strip_args(innermost) if caller["inl"] else elf
    return "other", f"{label} <- {lib}" if lib not in label else label, rest


def do_report(a):
    raw = json.load(open(a.raw))
    have = hashlib.sha256(open(a.bin, "rb").read()).hexdigest()
    if raw.get("sha256") not in (None, have):
        raise SystemExit(f"{a.bin} is not the binary the run counted ({raw['sha256'][:16]}...)")
    sym = Symbols(a.bin)
    parsed = []
    want = set()
    for c in raw["cells"]:
        threads, sites, maps, dropped = parse_dump(c["dump"])
        exe = [m for m in maps if m[3] == os.path.realpath(a.bin) or m[3] == a.bin]
        if not exe:
            exe = [m for m in maps if os.path.basename(m[3]) == os.path.basename(a.bin)]
        base = min(m[0] - m[2] for m in exe)
        end = max(m[1] for m in exe)
        for s in sites:
            for pc in s["stack"]:
                if base <= pc < end:
                    want.add(pc - base - 1)
        parsed.append((c, threads, sites, base, end, dropped))
    sym.resolve(want)

    out_cells = []
    for c, threads, sites, base, end, dropped in parsed:
        agg = collections.OrderedDict()
        for s in sites:
            kind, label, frames = classify(sym, base, end, s["stack"], s["size"])
            comm = threads.get(s["thread"], {}).get("comm", "?")
            key = (kind, label, s["size"], comm)
            e = agg.setdefault(key, {"kind": kind, "site": label, "size": s["size"],
                                     "thread": comm, "threads": set(), "allocs": 0,
                                     "frees_same": 0, "frees_other": 0, "stacks": 0,
                                     "example": None})
            e["threads"].add(s["thread"])
            e["allocs"] += s["allocs"]
            e["frees_same"] += s["frees_same"]
            e["frees_other"] += s["frees_other"]
            e["stacks"] += 1
            if e["example"] is None:
                e["example"] = [f"{f['elf']} | " + " < ".join(f"{i[0]} {i[1]}:{i[2]}" for i in f["inl"])
                                for f in frames[:8]]
        rows = sorted(agg.values(), key=lambda e: (e["kind"] != "frame", -e["allocs"], -e["size"]))
        for e in rows:
            e["threads"] = len(e["threads"])
        out_cells.append({k: c[k] for k in ("shape", "n", "cores", "sessions", "statements",
                                            "wall_s")} |
                         {"dropped": dropped, "threads": threads, "sites": rows})
    def listed(c, s):
        """A site a statement meets at least once in fifty (every site of an idle window)."""
        return (c["shape"] == "idle" or s["kind"] == "frame" or
                s["allocs"] * 50 >= max(c["statements"], 1))

    for c in out_cells:  # every site, listed or not
        S = c["sites"]
        c["totals"] = {
            "frame_allocs": sum(s["allocs"] for s in S if s["kind"] == "frame"),
            "other_allocs": sum(s["allocs"] for s in S if s["kind"] != "frame"),
            "frame_bytes": sum(s["allocs"] * s["size"] for s in S if s["kind"] == "frame"),
            "all_bytes": sum(s["allocs"] * s["size"] for s in S),
            "frees_other_thread": sum(s["frees_other"] for s in S),
            "frame_frees_other_thread": sum(s["frees_other"] for s in S if s["kind"] == "frame"),
            "frames_not_freed_in_window": sum(s["allocs"] - s["frees_same"] - s["frees_other"]
                                              for s in S if s["kind"] == "frame"),
            "listed_allocs": sum(s["allocs"] for s in S if listed(c, s)),
            "listed_bytes": sum(s["allocs"] * s["size"] for s in S if listed(c, s))}
    if a.json:
        # The listed sites, without their example stacks (`--stacks` keeps
        # everything); `totals` is over every site.
        def keep(c):
            return [s if a.stacks else {x: s[x] for x in s if x != "example"}
                    for s in c["sites"] if a.stacks or listed(c, s)]
        with open(a.json, "w") as f:
            json.dump({"bin": raw["bin"], "started": raw["started"], "seconds": raw["seconds"],
                       "args": raw["args"], "frames": sym.frames,
                       "cells": [c | {"sites": keep(c)} for c in out_cells]}, f)

    w = []
    w.append(f"Run started {raw['started']}, {raw['seconds']} s; K = {raw['args']['k']} "
             f"statements a session, warm-up {raw['args']['warm']}.\n")
    w.append("## Per statement, by shape\n")
    w.append("Every site of a window, listed below or not.\n")
    w.append("| cores | rows | shape | statements | frames a statement | other allocations a "
             "statement | all a statement | frame bytes a statement | all bytes a statement | "
             "bytes a statement at listed sites | frees on another thread | of them frames | "
             "frames not freed in the window |")
    w.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in out_cells:
        k = max(c["statements"], 1)
        t = c["totals"]
        fr, ot = t["frame_allocs"], t["other_allocs"]
        if c["shape"] == "idle":
            w.append(f"| {c['cores']} | - | idle {c['wall_s']} s | 0 | {fr} frames in all | "
                     f"{ot} allocations in all | {fr + ot} in all | - | - | - | "
                     f"{t['frees_other_thread']} frees | {t['frame_frees_other_thread']} frames | "
                     f"{t['frames_not_freed_in_window']} frames |")
        else:
            w.append(f"| {c['cores']} | {c['n']:,} | `{c['shape']}` | {c['statements']:,} | "
                     f"{fr / k:.2f} frames | {ot / k:.2f} allocations | {(fr + ot) / k:.2f} "
                     f"allocations | {t['frame_bytes'] / k:,.0f} B | {t['all_bytes'] / k:,.0f} B | "
                     f"{t['listed_bytes'] / k:,.0f} B | {t['frees_other_thread']:,} frees | "
                     f"{t['frame_frees_other_thread']} frames | "
                     f"{t['frames_not_freed_in_window']} frames |")
    w.append("")
    for c in out_cells:
        k = max(c["statements"], 1)
        if a.detail_n and c["n"] not in (0, a.detail_n):
            continue
        w.append(f"## cores = {c['cores']}, n = {c['n']}, {c['shape']} "
                 f"({c['statements']} statements, {c['sessions']} sessions, table overflow "
                 f"{c['dropped']})\n")
        w.append("| kind | site | size | thread name | threads | allocs | / stmt | "
                 "freed same thread | freed other thread | stacks |")
        w.append("|---|---|---|---|---|---|---|---|---|---|")
        for s in c["sites"]:
            if not listed(c, s):
                continue
            w.append(f"| {s['kind']} | `{s['site']}` | {s['size']:,} B | {s['thread']} | "
                     f"{s['threads']} | {s['allocs']:,} | "
                     f"{s['allocs'] / k:.3f} | {s['frees_same']} | {s['frees_other']} | {s['stacks']} |")
        w.append("")
    with open(a.out, "w") as f:
        f.write("\n".join(w))


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run")
    r.add_argument("--bin", required=True)
    r.add_argument("--workdir", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--cores", default="1,4")
    r.add_argument("--sizes", default="1000,10000")
    r.add_argument("--k", type=int, default=1000)
    r.add_argument("--warm", type=int, default=200)
    r.add_argument("--sessions-per-core", type=int, default=2)
    r.add_argument("--idle-s", type=float, default=2.0)
    t = sub.add_parser("report")
    t.add_argument("--bin", required=True)
    t.add_argument("--raw", required=True)
    t.add_argument("--out", required=True)
    t.add_argument("--json", default=None)
    t.add_argument("--stacks", action="store_true", help="keep every site and its stack")
    t.add_argument("--detail-n", type=int, default=0,
                   help="per-site tables for this row count only (0: every cell)")
    sh = sub.add_parser("share")
    sh.add_argument("--sites", required=True)
    sh.add_argument("--cpu", required=True)
    sh.add_argument("--replay", required=True, help="the allocreplay binary")
    sh.add_argument("--rounds", type=int, default=200000)
    sh.add_argument("--out", required=True)
    c = sub.add_parser("cpu")
    c.add_argument("--bin", required=True)
    c.add_argument("--workdir", required=True)
    c.add_argument("--out", required=True)
    c.add_argument("--shapes", default="point,named_point,update1")
    c.add_argument("--n", type=int, default=1000)
    c.add_argument("--k", type=int, default=20000)
    c.add_argument("--warm", type=int, default=500)
    c.add_argument("--rounds", type=int, default=5)
    fr = sub.add_parser("frames")
    fr.add_argument("--bin", required=True)
    fr.add_argument("--out", required=True)
    a = p.parse_args()
    if a.cmd == "frames":
        do_frames(a)
    elif a.cmd == "share":
        do_share(a)
    elif a.cmd == "run":
        do_run(a)
    elif a.cmd == "cpu":
        do_cpu(a)
    else:
        do_report(a)


if __name__ == "__main__":
    main()
