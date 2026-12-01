#!/usr/bin/env python3
"""DB's close measurement (DB-Q5): interleaved A/B of two server binaries.

    db_close.py --binA A --binB B --workdir DIR --port P --out OUT.jsonl
                [--cores 1,4] [--rounds 2] [--secs 20] [--warm 3] [--clients 4]
                [--cells select-pk:10000,update-lit:200,...] [--recovery-reps 3]
                [--no-recovery] [--server-cpus LIST] [--client-cpus LIST] [--ash-last]

Cells and their workloads are `tools/db_s0_premise.py`'s (imported, not
copied). Per cell a fresh server and data file from the named binary; the
cells run A then B, round after round (ABAB...). Per cell it writes one JSON
line carrying: statements and window seconds (client side, tag-checked),
per-statement latencies p0/p25/p50/p90/p99 in microseconds (client side),
server CPU (utime+stime of the server's pid, /proc, over the window) per
statement, the `SHOW META` deltas db_s0_premise reads plus `pool_fetch_images`
(absent from a binary that predates DB), `sys.checkpoints` rows finished in
the window, `sys.wait_stats` deltas, and `/proc/loadavg`.

Placement (FN-R7, `instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md`):
`--server-cpus` starts every server under `taskset -c LIST` and `--client-cpus`
pins this process, its client threads with it, to LIST; absent, the driver
pins nothing and behaves as before (a server started with `--client-cpus`
alone inherits the client's CPUs, so give both). Either way each line carries
`placement`: the two lists, the governor and `scaling_cur_freq` of the server's
CPUs at the window's start and end, and this process's CPU over the window in
CPUs (`client_cpus_used`) and as a share of the CPUs it may run on
(`client_share`). **The clients are threads of one CPython process**: the
interpreter runs one of them at a time and only their system calls overlap,
so the driver saturates at a `client_cpus_used` far below the CPUs it may run
on, and `client_share` alone does not say whether it is the bound
(`bench/v3.5.3/results-fn-s1a-*` gives the figure it was read at).

`--ash-last` (`bench/README.md`, "The last run of a repeated cell collects its
waits"): the last round's servers run with `ash_interval_ms = 100` and each of
its lines carries `ash`, `sys.ash` over the window grouped by core, state,
event and class with its sample and `late` counts, and `sys.meta`'s `ash`
fields at the window's end.

Recovery: one fixed workload (10,000-row table loaded, then --recovery-stmts
point UPDATEs spread over 4 clients), `kill -9`, restart on the same files,
and the wall time from exec to the first accepted connection is the mount.
Run once with the default checkpoint cadence and once with
`checkpoint_interval_ms = 600000` (the whole workload's log replays).
"""
import argparse, json, os, random, shutil, signal, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import db_s0_premise as P  # noqa: E402

P.FIELDS = P.FIELDS + ["pool_fetch_images"]


def pct(xs, q):
    xs = sorted(xs)
    if not xs:
        return None
    i = min(len(xs) - 1, int(q / 100.0 * len(xs)))
    return xs[i]


def cpu_ticks(pid):
    with open(f"/proc/{pid}/stat") as f:
        s = f.read().rsplit(")", 1)[1].split()
    return int(s[11]) + int(s[12])  # utime + stime


SERVER_CPUS = None  # --server-cpus: a taskset list every server starts under


def cpu_list(spec):
    """'0-3,8' -> [0, 1, 2, 3, 8]"""
    out = []
    for part in spec.split(","):
        lo, _, hi = part.partition("-")
        out += range(int(lo), int(hi or lo) + 1)
    return out


def clock(cpus):
    """(governors in use, {cpu: scaling_cur_freq in kHz}) of `cpus`; a CPU
    with no cpufreq directory reads None."""
    gov, khz = set(), {}
    for c in cpus:
        d = f"/sys/devices/system/cpu/cpu{c}/cpufreq/"
        try:
            gov.add(open(d + "scaling_governor").read().strip())
            khz[c] = int(open(d + "scaling_cur_freq").read())
        except OSError:
            khz[c] = None
    return sorted(gov), khz


def num(x):
    """A KWP value as an int: an 8-byte little-endian word or decimal text."""
    if x is None:
        return None
    return int.from_bytes(x, "little", signed=True) if len(x) == 8 else int(x.decode())


def ash_mark(conn):
    """The newest `sys.ash` sample's time, 0 where the ring is empty."""
    _, rows, _, _ = conn.execute("SELECT sample_ts_us FROM sys.ash")
    return max([num(r[0]) for r in rows] or [0])


def ash_window(conn, mark):
    """`sys.ash` after `mark`: sample instants a core, and [core, state,
    event, class, samples, late] rows, most samples first. Grouped here: the
    engine refuses an aggregate over a catalog view."""
    _, rows, _, _ = conn.execute("SELECT sample_ts_us, core, state, event, class, late FROM sys.ash "
                                 f"WHERE sample_ts_us > {mark}")
    g, instants = {}, {}
    for r in rows:
        core = num(r[1])
        k = (core, (r[2] or b"").decode(), (r[3] or b"").decode(), (r[4] or b"").decode())
        a = g.setdefault(k, [0, 0])
        a[0] += 1
        a[1] += num(r[5]) or 0
        instants.setdefault(core, set()).add(num(r[0]))
    _, meta, _, _ = conn.execute("SELECT * FROM sys.meta")
    return {"samples": len(rows), "instants_by_core": {str(c): len(v) for c, v in sorted(instants.items())},
            "groups": sorted(([*k, *v] for k, v in g.items()), key=lambda x: -x[4]),
            "meta": {r[1].decode(): r[2].decode() for r in meta if (r[0] or b"") == b"ash"}}


def wait_stats(conn):
    _, rows, _, _ = conn.execute("SELECT core, event, count, total_us FROM sys.wait_stats")
    tot, per = {}, {}
    for r in rows:
        ev = (r[1] or b"").decode()
        c, t = num(r[2]) or 0, num(r[3]) or 0
        if r[0] is None:
            tot[ev] = (c, t)
        else:
            a = per.get(ev, (0, 0))
            per[ev] = (a[0] + c, a[1] + t)
    return tot or per


def make_server(binary, a, tag, frames, extra=""):
    class A:  # the Server's view of the namespace
        pass
    o = A()
    o.workdir, o.port, o.cores, o.durability, o.bin = a.workdir, a.port, a.cores, a.durability, binary
    return o


class Srv(P.Server):
    def __init__(self, binary, workdir, port, cores, tag, frames, extra=""):
        os.makedirs(workdir, exist_ok=True)
        self.data = os.path.join(workdir, f"db-{tag}.db")
        conf = os.path.join(workdir, f"db-{tag}.conf")
        for p in (self.data,):
            if os.path.exists(p):
                os.remove(p)
        shutil.rmtree(self.data + ".wal", ignore_errors=True)
        with open(conf, "w") as f:
            f.write(f"data_file = {self.data}\nport = {port}\ncores = {cores}\n"
                    f"durability = group\nbuffer_pool_frames = {frames}\n"
                    f"log_file = db-{tag}.log\nlog_dir = {workdir}\nlog_level = warn\n{extra}")
        self.conf, self.workdir, self.port, self.bin, self.tag = conf, workdir, port, binary, tag
        self.start()

    def start(self):
        self.err = open(os.path.join(self.workdir, f"db-{self.tag}.stderr"), "a")
        t0 = time.time()
        pin = ["taskset", "-c", SERVER_CPUS] if SERVER_CPUS else []
        self.proc = subprocess.Popen(pin + [self.bin, "--config", self.conf], stdout=self.err,
                                     stderr=subprocess.STDOUT)
        while True:
            try:
                self.conn = kwp.Connection("127.0.0.1", self.port, timeout=300)
                break
            except OSError:
                if time.time() - t0 > 300 or self.proc.poll() is not None:
                    raise SystemExit("server did not listen")
                time.sleep(0.005)
        self.mount_s = time.time() - t0


class Args:
    pass


def drive_lat(make, clients, port, seconds, bad):
    lats = [[] for _ in range(clients)]
    conns = [kwp.Connection("127.0.0.1", port, timeout=300) for _ in range(clients)]
    end = time.time() + seconds
    pc = time.perf_counter

    def run(tid):
        one, tag = make(tid)
        c, L = conns[tid], lats[tid]
        while time.time() < end:
            t0 = pc()
            t, _, _, err = one(c)
            L.append(pc() - t0)
            if not t.startswith(tag):
                bad[0] += 1
    ths = [threading.Thread(target=run, args=(t,)) for t in range(clients)]
    for t in ths:
        t.start()
    return conns, ths, lats


def cell(binary, label, a, cores, spec, progress, ash=False):
    parts = spec.split(":")
    shape, rows = parts[0], int(parts[1])
    frames = int(parts[2]) if len(parts) > 2 else 65536
    tag = f"{label}-{shape}-{rows}-c{cores}"
    srv = Srv(binary, a.workdir, a.port, cores, tag, frames, "ash_interval_ms = 100\n" if ash else "")
    try:
        # Where the server may run: its taskset list, else what it inherited.
        scpus = cpu_list(SERVER_CPUS) if SERVER_CPUS else sorted(os.sched_getaffinity(srv.proc.pid))
        ccpus = sorted(os.sched_getaffinity(0))
        args = Args()
        args.clients = a.clients
        setup, needle, make = P.workload(shape, rows, args)
        t_load = time.time()
        setup(srv.conn)
        load_s = time.time() - t_load
        bad = [0]
        conns, ths, _ = drive_lat(make, a.clients, a.port, a.warm, bad)
        for t in ths:
            t.join()
        for c in conns:
            c.close()
        ck0 = max([r["seq"] for r in P.checkpoints(srv.conn)] or [0])
        m0, s0, w0s = P.meta(srv.conn), P.stmt_stats(srv.conn, needle), wait_stats(srv.conn)
        mark = ash_mark(srv.conn) if ash else 0
        gov, khz0 = clock(scpus)
        cpu0, own0, w0 = cpu_ticks(srv.proc.pid), time.process_time(), time.time()
        conns, ths, lats = drive_lat(make, a.clients, a.port, a.secs, bad)
        for t in ths:
            t.join()
        w1, own1, cpu1 = time.time(), time.process_time(), cpu_ticks(srv.proc.pid)
        khz1 = clock(scpus)[1]
        for c in conns:
            c.close()
        m1, s1, w1s = P.meta(srv.conn), P.stmt_stats(srv.conn, needle), wait_stats(srv.conn)
        ck = [r for r in P.checkpoints(srv.conn) if r["seq"] > ck0]
        allv = [x for L in lats for x in L]
        n = len(allv)
        tick = os.sysconf("SC_CLK_TCK")
        d = {k: (m1[k] - m0[k]) if m1[k] is not None and m0[k] is not None else None
             for k in P.FIELDS}
        d.update({"stmt_" + k: s1[k] - s0[k] for k in s1})
        waits = {}
        for ev in w1s:
            c1, t1 = w1s[ev]
            c0, t0 = w0s.get(ev, (0, 0))
            if c1 - c0 or t1 - t0:
                waits[ev] = [c1 - c0, t1 - t0]
        res = {"label": label, "cell": f"{shape}-{rows}-c{cores}", "shape": shape, "rows": rows,
               "cores": cores, "window_s": w1 - w0, "statements": n, "bad": bad[0],
               "stmt_per_s": n / (w1 - w0), "load_s": load_s,
               "lat_us": {q: pct(allv, q) * 1e6 for q in (0, 25, 50, 90, 99)} if n else None,
               "lat_mean_us": sum(allv) / n * 1e6 if n else None,
               "cpu_s": (cpu1 - cpu0) / tick, "cpu_us_per_stmt": (cpu1 - cpu0) / tick * 1e6 / n if n else None,
               "loadavg": open("/proc/loadavg").read().split()[0],
               "delta": d, "checkpoints": ck, "waits_us": waits,
               "placement": {"server_cpus": SERVER_CPUS, "client_cpus": a.client_cpus, "governor": gov,
                             "server_khz_start": khz0, "server_khz_end": khz1,
                             "client_cpu_s": own1 - own0, "client_cpus_used": (own1 - own0) / (w1 - w0),
                             "client_share": (own1 - own0) / (w1 - w0) / len(ccpus)}}
        if ash:
            res["ash"] = ash_window(srv.conn, mark)
        progress(f"{tag}: {n} stmts {n/(w1-w0):.0f}/s cpu/stmt {res['cpu_us_per_stmt']:.1f}us "
                 f"bad={bad[0]} ck={len(ck)} load1={res['loadavg']}")
        return res
    finally:
        srv.stop()


def recovery(binary, label, a, rep, interval_ms, progress):
    tag = f"{label}-recovery-{a.recovery_rows}-{interval_ms}-r{rep}"
    extra = f"checkpoint_interval_ms = {interval_ms}\n" if interval_ms else ""
    srv = Srv(binary, a.workdir, a.port, 1, tag, 65536, extra)
    args = Args()
    args.clients = a.clients
    setup, needle, make = P.workload("update-lit", a.recovery_rows, args)
    setup(srv.conn)
    per = a.recovery_stmts // a.clients
    bad = [0]
    conns = [kwp.Connection("127.0.0.1", a.port, timeout=300) for _ in range(a.clients)]

    def run(tid):
        one, t = make(tid)
        for _ in range(per):
            r = one(conns[tid])
            if not r[0].startswith(t):
                bad[0] += 1
    ths = [threading.Thread(target=run, args=(t,)) for t in range(a.clients)]
    t0 = time.time()
    for t in ths:
        t.start()
    for t in ths:
        t.join()
    work_s = time.time() - t0
    m = P.meta(srv.conn)
    for c in conns:
        c.close()
    try:
        srv.conn.close()
    except OSError:
        pass
    srv.proc.send_signal(signal.SIGKILL)
    srv.proc.wait()
    srv.err.close()
    walsz = sum(os.path.getsize(os.path.join(dp, f)) for dp, _, fs in os.walk(srv.data + ".wal")
                for f in fs) if os.path.isdir(srv.data + ".wal") else None
    srv.start()  # the mount: exec to first accepted connection
    mount_s = srv.mount_s
    m2 = P.meta(srv.conn)
    try:
        _, rows, tg, _ = srv.conn.execute("SELECT COUNT(*) FROM t")
    except Exception as e:  # noqa
        rows = repr(e)
    res = {"label": label, "recovery": True, "interval_ms": interval_ms or "default", "rep": rep, "rows": a.recovery_rows,
           "statements": per * a.clients, "bad": bad[0], "work_s": work_s,
           "wal_append_lsn_at_kill": m["wal_append_lsn"], "wal_dir_bytes": walsz,
           "mount_s": mount_s, "count_after": repr(rows)[:80],
           "pool_fetch_images_before_kill": m.get("pool_fetch_images")}
    progress(f"{tag}: work {work_s:.1f}s lsn {m['wal_append_lsn']} mount {mount_s:.3f}s")
    srv.stop()
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--binA", required=True)
    ap.add_argument("--binB", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--cores", default="1,4")
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--secs", type=float, default=20)
    ap.add_argument("--warm", type=float, default=3)
    ap.add_argument("--clients", type=int, default=4)
    ap.add_argument("--cells", default="select-pk:10000,update-lit:200,update-lit:1000,"
                    "update-lit:10000,update-lit:100000,update-spill-assign:10000,insert:0")
    ap.add_argument("--pressure", default="update-lit:1000000:2048")
    ap.add_argument("--recovery-reps", type=int, default=3)
    ap.add_argument("--recovery-stmts", type=int, default=40000)
    ap.add_argument("--recovery-rows", type=int, default=10000)
    ap.add_argument("--recovery-intervals", default="0,600000")
    ap.add_argument("--no-recovery", action="store_true")
    ap.add_argument("--only-recovery", action="store_true")
    ap.add_argument("--server-cpus")
    ap.add_argument("--client-cpus")
    ap.add_argument("--ash-last", action="store_true")
    ap.add_argument("--out", required=True)
    a = ap.parse_args()
    global SERVER_CPUS
    SERVER_CPUS = a.server_cpus
    if a.client_cpus:
        os.sched_setaffinity(0, cpu_list(a.client_cpus))  # before any client thread exists
    a.durability = "group"
    os.makedirs(a.workdir, exist_ok=True)
    plog = os.path.join(a.workdir, "progress.log")

    def progress(msg):
        with open(plog, "a") as f:
            f.write(time.strftime("%H:%M:%S ") + msg + "\n")
    bins = [("A", a.binA), ("B", a.binB)]
    with open(a.out, "a") as out:
        if not a.only_recovery:
            for rnd in range(1, a.rounds + 1):
                plan = [(c, s) for c in a.cores.split(",") for s in a.cells.split(",") if s]
                plan += [(1, a.pressure)] if a.pressure else []
                for cores, spec in plan:
                    for label, b in bins:
                        r = cell(b, label, a, int(cores), spec, progress, ash=a.ash_last and rnd == a.rounds)
                        r["round"] = rnd
                        out.write(json.dumps(r) + "\n")
                        out.flush()
        if not a.no_recovery:
            for rep in range(1, a.recovery_reps + 1):
                for iv in [int(x) for x in a.recovery_intervals.split(",")]:
                    for label, b in bins:
                        r = recovery(b, label, a, rep, iv, progress)
                        out.write(json.dumps(r) + "\n")
                        out.flush()
    progress("ALL DONE")


if __name__ == "__main__":
    main()
