#!/usr/bin/env python3
"""GD-S2's reading: DK's M1 over GD-S1's cuts, with both same-binary controls in the run.

`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` section 6 (GD-S2).
The shapes, the preload, the statements and the CPU reading are
`tools/dk_close.py`'s, imported, not copied. What differs from its `m1`:

- **Four arms in one run**: A (the opening commit's export), A2 (a second
  server from A's file), Acopy (a server from a byte copy of A's file at
  another path) and B (GD-S1's head). A2 - A and Acopy - A are the floor,
  read in the same rounds as B - A.
- **`--cores`**: every arm's server runs with that many reactors; the
  statements still arrive on one connection. `dk_close.py`'s M1 is one core
  only.
- **Pinning is the host's** (`--server-cpus`, `--driver-cpus`): a server's
  reactors take the first `cores` of `--server-cpus` through its
  `reactor_cpus` (its other threads are not pinned), the same CPUs for
  every arm, and nothing is rotated; the driver keeps to `--driver-cpus`.
- **One server is alive at a time.** An idle server is not idle on CPU (its
  reactors poll: tens of ms a second a core on the host this was written
  on, where `SIGSTOP` does not hold a process either: PRoot), so an arm's
  turn in a round is a fresh server that runs an untimed warm-up block and
  then every cell of the round, and is stopped before the next arm starts.
  The arm order is rotated a round and not reversed - with four arms a
  reversal on odd rounds keeps each arm on places of one parity - so every
  arm takes every place once in four rounds; `--rounds` is best a multiple
  of four. A cell's place in a turn is the same for every arm, and an
  arm's blocks for one cell are a turn apart from the next arm's, not
  interleaved a cell at a time.
- **Waits, last run** (`bench/README.md`): after the last round the cells
  are run once more on a server of B's binary with `ash_interval_ms = 100`;
  `sys.wait_stats` is read before and after each block, and `sys.ash`
  after it - the ring as it stands, cumulative since the server started,
  so a block's samples are a read less the read before. Its CPU is
  reported beside the cell and is in no arm's figure.

    gd_s2_m1.py run --binA A --binAcopy A' --binB B --workdir D --out OUT.json
                    [--cores 1,4] [--sizes 1000,10000] [--rounds 8] [--heartbeat F]
    gd_s2_m1.py report --json OUT.json --out TABLES.md
"""
import argparse, collections, hashlib, json, os, statistics, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dk_close as dk  # noqa: E402

ARMS = ["A", "A2", "Acopy", "B"]
SHAPES = ["point", "insert1", "named", "ixinsert", "update1"]
PORTS = {"A": 15791, "A2": 15792, "Acopy": 15793, "B": 15794, "Bash": 15795}


def read_view(c, q):
    """A view's rows rendered by their declared types, or the refusal."""
    try:
        fields, rows, _, _ = c.execute(q)
    except kwp.KwpError as e:
        return f"refused {e.code} {e.message}"
    return [[kwp.render_value(f, v) for f, v in zip(fields, r)] for r in rows]


def ash_read(c):
    """`sys.ash` counted by core, state, event and class here (the engine
    refuses an aggregate over a catalog view), and `sys.wait_stats` as read."""
    ash = read_view(c, "SELECT core, state, event, class FROM sys.ash")
    if not isinstance(ash, str):
        ash = collections.Counter(" / ".join(r) for r in ash).most_common()
    return {"ash": ash, "wait_stats": read_view(c, "SELECT * FROM sys.wait_stats")}


def block(srv, conn, stmts, tag):
    """One timed block: server CPU a statement (us) and the client's latencies."""
    lats = []
    t0 = dk.cpu_ns(srv.proc.pid)
    for q in stmts:
        t = time.perf_counter()
        try:
            conn.execute(q)
        except kwp.KwpError as e:
            raise SystemExit(f"m1 {tag} refused: {e.code} {e.message}")
        lats.append(time.perf_counter() - t)
    t1 = dk.cpu_ns(srv.proc.pid)
    return (t1 - t0) / 1000.0 / len(stmts), lats


def arm_round(a, binary, x, cores, cpus, r, ash=False):
    """One arm's turn in a round: a fresh server, alone on the host, every
    cell of the round in the same order; then the server is stopped."""
    srv = dk.Server(binary, a.workdir, f"c{cores}{x}", PORTS[x], cores, cpus,
                    extra_conf="ash_interval_ms = 100\n" if ash else "")
    conn = srv.conn()
    res = {}
    try:
        # A fresh server's first statements and first seconds are its dearest:
        # an untimed block on a relation of its own, then the idle reading.
        dk.prepare(conn, "point", f"warm_{r}", 1000, 1)
        for q in dk.statements("point", f"warm_{r}", 1000, a.warm, 2):
            conn.execute(q)
        time.sleep(a.settle_s)
        i0 = dk.cpu_ns(srv.proc.pid)
        time.sleep(a.idle_s)
        res["idle"] = (dk.cpu_ns(srv.proc.pid) - i0) / 1000.0 / a.idle_s
        for n in [int(v) for v in a.sizes.split(",")]:
            for shape in SHAPES:
                k = a.k_point if shape == "point" else a.k
                table = f"t_{shape}_{n}_{r}"
                dk.prepare(conn, shape, table, n, 7000 + r)
                s = dk.statements(shape, table, n, k, 9000 + r)
                before = read_view(conn, "SELECT * FROM sys.wait_stats") if ash else None
                w0 = time.perf_counter()
                c, lats = block(srv, conn, s, f"{x} {shape}")
                window = round(time.perf_counter() - w0, 3)
                cell = {"cpu": c, "lats": lats, "stmts": len(s)}
                if ash:
                    cell["waits"] = ash_read(conn)
                    cell["waits"].update({"wait_stats_before": before, "window_s": window})
                res[(n, shape)] = cell
        return res
    finally:
        conn.close()
        srv.stop()


def run_cores(a, cores, beat):
    binary = {"A": a.binA, "A2": a.binA, "Acopy": a.binAcopy, "B": a.binB}
    scpus = [int(x) for x in a.server_cpus.split(",")]
    cpus = scpus[:cores]
    sizes = [int(v) for v in a.sizes.split(",")]
    cpu = {(n, sh): {x: [] for x in ARMS} for n in sizes for sh in SHAPES}
    lat = {(n, sh): {x: [] for x in ARMS} for n in sizes for sh in SHAPES}
    idle = {x: [] for x in ARMS}
    hosts = []
    for r in range(a.rounds):
        order = ARMS[r % 4:] + ARMS[:r % 4]
        hosts.append(dk.host_state())
        for x in order:
            res = arm_round(a, binary[x], x, cores, cpus, r)
            idle[x].append(round(res.pop("idle"), 1))
            for key, cell in res.items():
                cpu[key][x].append(cell["cpu"])
                lat[key][x].extend(cell["lats"])
        beat(f"cores={cores} round {r} done " + " ".join(
            f"{x}={cpu[(sizes[0], 'point')][x][-1]:.1f}" for x in ARMS))
    # The last run, under the sampler: B's binary, a server of its own.
    last = arm_round(a, a.binB, "Bash", cores, cpus, a.rounds, ash=True)
    out = {"idle_cpu_us_per_s": idle, "idle_cpu_us_per_s_last_run": round(last.pop("idle"), 1),
           "host_by_round": hosts}
    for (n, shape), c in cpu.items():
        l = last[(n, shape)]
        waits = l["waits"]
        waits.update({"cpu_us": l["cpu"], "lat": dk.lat_summary(l["lats"]), "stmts": l["stmts"]})
        out.setdefault(str(n), {})[shape] = {
            "stmts_per_block": l["stmts"], "rounds": a.rounds, "cpu_us": c,
            "lat": {x: dk.lat_summary(lat[(n, shape)][x]) for x in ARMS},
            "waits_last_run": waits}
    beat(f"cores={cores} last run done")
    return out


def do_run(a):
    os.makedirs(a.workdir, exist_ok=True)
    try:
        os.sched_setaffinity(0, {int(x) for x in a.driver_cpus.split(",")})
    except OSError:
        pass

    def beat(line):
        msg = f"{time.strftime('%H:%M:%S', time.gmtime())} {line}"
        print(msg, flush=True)
        if a.heartbeat:
            with open(a.heartbeat, "a") as f:
                f.write(msg + "\n")

    rep = {"sha256": {k: hashlib.sha256(open(v, "rb").read()).hexdigest()
                      for k, v in (("A", a.binA), ("Acopy", a.binAcopy), ("B", a.binB))},
           "started": time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()),
           "host_before": dk.host_state(), "args": vars(a), "cores": {}}
    beat("start")
    t0 = time.time()
    for cores in [int(x) for x in a.cores.split(",")]:
        rep["cores"][str(cores)] = run_cores(a, cores, beat)
        with open(a.out, "w") as f:
            json.dump(rep, f, indent=1)
    rep["host_after"] = dk.host_state()
    rep["ended"] = time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())
    rep["elapsed_s"] = round(time.time() - t0, 1)
    with open(a.out, "w") as f:
        json.dump(rep, f, indent=1)
    beat("end")


def med(xs):
    return statistics.median(xs)


def paired(cpu, x):
    """x - A, round by round: median and range."""
    d = [b - a for a, b in zip(cpu["A"], cpu[x])]
    return med(d), min(d), max(d)


def do_report(a):
    rep = json.load(open(a.json))
    L = []
    w = L.append
    for cores, cells in rep["cores"].items():
        w(f"### `cores = {cores}`\n")
        w("Idle, each server after its warm-up and before its cells, us of CPU a second of wall (median [min, max] over the rounds): "
          + ", ".join(f"{x} {med(v):,.0f} [{min(v):,.0f}, {max(v):,.0f}]"
                      for x, v in cells["idle_cpu_us_per_s"].items())
          + f"; the last run's server {cells['idle_cpu_us_per_s_last_run']:,.0f}.\n")
        w("| rows | shape | statements a block x rounds | A, us a statement (median [min, max]) | A2 | Acopy | B "
          "| A2 - A (median [min, max]) | Acopy - A | B - A | B - A, of A | outside both controls' ranges |")
        w("|---|---|---|---|---|---|---|---|---|---|---|---|")
        for n, shapes in cells.items():
            if not n.isdigit():
                continue
            for shape, c in shapes.items():
                cpu = c["cpu_us"]
                arm = {x: f"{med(cpu[x]):.2f} [{min(cpu[x]):.2f}, {max(cpu[x]):.2f}]" for x in ARMS}
                p = {x: paired(cpu, x) for x in ("A2", "Acopy", "B")}
                ps = {x: f"{v[0]:+.2f} [{v[1]:+.2f}, {v[2]:+.2f}]" for x, v in p.items()}
                lo = min(p["A2"][1], p["Acopy"][1])
                hi = max(p["A2"][2], p["Acopy"][2])
                outside = "yes" if (p["B"][0] < lo or p["B"][0] > hi) else "no"
                w(f"| {int(n):,} | `{shape}` | {c['stmts_per_block']:,} x {c['rounds']} | {arm['A']} | {arm['A2']} "
                  f"| {arm['Acopy']} | {arm['B']} | {ps['A2']} | {ps['Acopy']} | {ps['B']} "
                  f"| {100 * p['B'][0] / med(cpu['A']):+.2f} % | {outside} |")
        w("")
        w("Client latency, us a statement, every round pooled (p0 / p25 / p50 / p95 / p99):\n")
        w("| rows | shape | A | A2 | Acopy | B |")
        w("|---|---|---|---|---|---|")
        for n, shapes in cells.items():
            if not n.isdigit():
                continue
            for shape, c in shapes.items():
                w(f"| {int(n):,} | `{shape}` | " + " | ".join(
                    " / ".join(f"{c['lat'][x][f'p{q}']:.0f}" for q in (0, 25, 50, 95, 99))
                    for x in ARMS) + " |")
        w("")
        w("Waits (last run): B's binary on a server of its own, `ash_interval_ms = 100`, every cell once more.\n")
        w("| rows | shape | window | statements | server CPU, us a statement | `sys.ash` ring after the cell, cumulative since the server's start | by core / state / event / class |")
        w("|---|---|---|---|---|---|---|")
        for n, shapes in cells.items():
            if not n.isdigit():
                continue
            for shape, c in shapes.items():
                wl = c["waits_last_run"]
                ash = wl["ash"]
                if isinstance(ash, str):
                    cnt, txt = "-", ash
                else:
                    cnt = sum(v for _, v in ash)
                    txt = "; ".join(f"{k}: {v}" for k, v in ash[:6]) or "none"
                w(f"| {int(n):,} | `{shape}` | {wl['window_s']} s | {wl['stmts']:,} | {wl['cpu_us']:.2f} "
                  f"| {cnt} | {txt} |")
        w("")
    with open(a.out, "w") as f:
        f.write("\n".join(L) + "\n")


def main():
    p = argparse.ArgumentParser()
    sub = p.add_subparsers(dest="cmd", required=True)
    r = sub.add_parser("run")
    r.add_argument("--binA", required=True)
    r.add_argument("--binAcopy", required=True)
    r.add_argument("--binB", required=True)
    r.add_argument("--workdir", required=True)
    r.add_argument("--out", required=True)
    r.add_argument("--cores", default="1,4")
    r.add_argument("--sizes", default="1000,10000")
    r.add_argument("--rounds", type=int, default=8)
    r.add_argument("--k", type=int, default=200)
    r.add_argument("--k-point", type=int, default=1000)
    r.add_argument("--idle-s", type=float, default=2.0)
    r.add_argument("--settle-s", type=float, default=1.0)
    r.add_argument("--warm", type=int, default=300)
    r.add_argument("--server-cpus", default="3,2,1,0")
    r.add_argument("--driver-cpus", default="0,1,2")
    r.add_argument("--heartbeat", default=None)
    t = sub.add_parser("report")
    t.add_argument("--json", required=True)
    t.add_argument("--out", required=True)
    a = p.parse_args()
    {"run": do_run, "report": do_report}[a.cmd](a)


if __name__ == "__main__":
    main()
