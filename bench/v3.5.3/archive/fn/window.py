#!/usr/bin/env python3
"""window.py <engine> <status-file> <secs> <server-cpus> <harness-cpus> <port> <out.json> <tools-dir> <ash 0|1> <added-rtt-us>

The mix window's readings of one FN cell, taken beside eqbench and never by
it (the timed path is not touched):

- FN-R7: the governor and `scaling_cur_freq` of the server's CPUs at the
  window's start and end, and the harness process's CPU over the window from
  `/proc/<pid>/stat`, in CPUs and as a share of the CPUs it is pinned to.
- `bench/README.md`, "The last run of a repeated cell collects its waits",
  where <ash> is 1: for KDS `sys.ash` over the window (the server then runs
  `ash_interval_ms = 100`), the deltas of `sys.wait_stats` and
  `sys.wait_histogram` by core and event, `sys.lock_waits` and `sys.meta`'s
  `ash` and dropped fields as the reading session's core holds them; for
  PostgreSQL `pg_stat_activity`'s client backends by state and wait event at
  10 Hz, one psql session's `\\watch`.
- FN-R8, where <added-rtt-us> is above 0: the round trip is armed at the
  first timed phase, so the load runs at the namespace's own round trip and
  every timed phase under the added one.

The window opens 0.5 s after the status file's "phase mix" - eqbench notes
the phase, then looks its sessions up and takes its profile snapshot before
the first operation - and closes 1.5 s short of <secs> after the note, so
both ends lie inside the mix. The readers are the close
driver's (tools/db_close.py).
"""
import json, os, subprocess, sys, time

engine, status, secs, scpus, hcpus, port, out, tools, ash, rtt = sys.argv[1:11]
secs, port, ash, rtt = float(secs), int(port), ash == "1", int(rtt)
sys.path.insert(0, tools)
import db_close as D  # noqa: E402
import kwp  # noqa: E402


def seen(mark):
    try:
        return mark in open(status).read()
    except OSError:
        return False


def wait_for(mark):
    while not seen(mark):
        time.sleep(0.05)


def harness_pid():
    """The eqbench process this cell started: the one whose arguments name
    this cell's status file."""
    for p in os.listdir("/proc"):
        if not p.isdigit():
            continue
        try:
            if open(f"/proc/{p}/comm").read().strip() == "eqbench" and \
                    status.encode() in open(f"/proc/{p}/cmdline", "rb").read().split(b"\0"):
                return int(p)
        except OSError:
            pass
    return None


def kds_read(c):
    o = {}
    _, rows, _, _ = c.execute("SELECT core, event, class, count, total_us FROM sys.wait_stats")
    o["wait_stats"] = {(D.num(r[0]), r[1].decode()): (r[2].decode(), D.num(r[3]), D.num(r[4])) for r in rows}
    _, rows, _, _ = c.execute("SELECT core, event, bucket, lo_us, count FROM sys.wait_histogram")
    o["wait_histogram"] = {(D.num(r[0]), r[1].decode(), D.num(r[2])): (D.num(r[3]), D.num(r[4])) for r in rows}
    _, rows, _, _ = c.execute("SELECT seq, waited_us, unit, mode, outcome FROM sys.lock_waits")
    o["lock_waits"] = [(D.num(r[0]), D.num(r[1]), r[2].decode(), r[3].decode(), r[4].decode()) for r in rows]
    _, rows, _, _ = c.execute("SELECT * FROM sys.meta")
    o["meta"] = {r[1].decode(): r[2].decode() for r in rows if r[1].endswith(b"_dropped") or r[0] == b"ash"}
    return o


def kds_delta(a, b):
    ws = [[k[0], k[1], v[0], v[1] - a["wait_stats"].get(k, (0, 0, 0))[1], v[2] - a["wait_stats"].get(k, (0, 0, 0))[2]]
          for k, v in b["wait_stats"].items()]
    wh = [[k[0], k[1], k[2], v[0], v[1] - a["wait_histogram"].get(k, (0, 0))[1]] for k, v in b["wait_histogram"].items()]
    seq0 = max([r[0] for r in a["lock_waits"]] or [0])
    lw = {}
    for seq, us, unit, mode, outcome in b["lock_waits"]:
        if seq > seq0:
            g = lw.setdefault(f"{unit} {mode} {outcome}", [0, 0, 0])
            g[0], g[1], g[2] = g[0] + 1, g[1] + us, max(g[2], us)
    return {"wait_stats": sorted([r for r in ws if r[3] or r[4]], key=lambda r: -r[4]),  # core, event, class, count, total_us
            "wait_histogram": sorted((r for r in wh if r[4]), key=lambda r: (r[1], r[0] is not None, r[0] or 0, r[2])),
            "lock_waits": lw,  # "unit mode outcome": n, total_us, max_us - of the rows the log still held
            "meta_start": a["meta"], "meta_end": b["meta"]}


wait_for("phase ")
res = {"engine": engine, "server_cpus": scpus, "harness_cpus": hcpus, "added_rtt_us": rtt}
if rtt:
    r = subprocess.run([os.path.join(tools, "rtt_arm.sh"), str(rtt), str(port), "nomeasure"], capture_output=True, text=True)
    res["rtt_armed"] = {"at_unix": time.time(), "rc": r.returncode, "line": (r.stdout + r.stderr).strip()}
wait_for("phase mix")
time.sleep(0.5)
pid, S, H = harness_pid(), D.cpu_list(scpus), D.cpu_list(hcpus)
conn = snap = pgw = None
if ash and engine == "kds":
    conn = kwp.Connection("127.0.0.1", port, timeout=60)
    mark, snap = D.ash_mark(conn), kds_read(conn)
elif ash:
    n = int((secs - 2.0) * 10)
    pgw = subprocess.Popen(["podman", "exec", "-i", "eq-pg", "psql", "-h", "127.0.0.1", "-p", str(port), "-U", "postgres",
                            "-d", "bench", "-At"], stdin=subprocess.PIPE, stdout=open(out + ".pgact", "w"),
                           stderr=subprocess.STDOUT, text=True)
    pgw.stdin.write("select extract(epoch from now())::text, state, coalesce(wait_event_type, 'none'), coalesce(wait_event, 'none'), count(*) "
                    "from pg_stat_activity where backend_type = 'client backend' and pid <> pg_backend_pid() "
                    f"group by 2, 3, 4 \\watch i=0.1 c={n}\n")
    pgw.stdin.close()
gov, khz0 = D.clock(S)
t0, h0 = time.time(), D.cpu_ticks(pid) if pid else None
time.sleep(max(1.0, secs - 2.0))
t1, h1 = time.time(), D.cpu_ticks(pid) if pid else None
khz1 = D.clock(S)[1]
res.update({"window_s": t1 - t0, "window_start_unix": t0, "governor": gov, "server_khz_start": khz0, "server_khz_end": khz1,
            "harness_pid": pid})
if pid:
    cpu_s = (h1 - h0) / os.sysconf("SC_CLK_TCK")
    res.update({"harness_cpu_s": cpu_s, "harness_cpus_used": cpu_s / (t1 - t0), "harness_share": cpu_s / (t1 - t0) / len(H)})
if conn:
    res["ash"] = D.ash_window(conn, mark)
    res["kds"] = kds_delta(snap, kds_read(conn))
    conn.close()
if pgw:
    try:
        pgw.wait(timeout=5)
    except subprocess.TimeoutExpired:  # a slow psql is cut; what it wrote inside the window is kept
        pgw.kill()
        pgw.wait()
        res["pg_activity_cut"] = True
    g, instants = {}, set()
    for line in open(out + ".pgact"):
        f = line.rstrip("\n").split("|")  # sample time, state, wait type, wait event, backends
        # \watch's sleeps come after each query, so its last samples can fall
        # past the window, and the mix: those are not kept.
        if len(f) == 5 and f[4].isdigit() and float(f[0]) <= t1:
            g[tuple(f[1:4])] = g.get(tuple(f[1:4]), 0) + int(f[4])
            instants.add(f[0])
    res["pg_activity"] = {"instants": len(instants), "groups": sorted(([*k, v] for k, v in g.items()), key=lambda x: -x[3])}
    os.remove(out + ".pgact")
with open(out + ".part", "w") as f:
    json.dump(res, f)
os.rename(out + ".part", out)
