#!/usr/bin/env python3
"""SCHED-AA-002-S3: S1's sidecar with a third flag, `yield` (call_yields_to_durable_commit, sched_aa_s3.hpp); arm A
is off (no flag), arm B `yield`. SCHED-AA-002-S1 (from SCHED-AA-001-S2's sidecar_s2.py): the two arms are sets of flag files, from the
environment: S1_ARM_A and S1_ARM_B, each a comma list of `p5` (the slot's kick rule) and `ask` (the writer's
self-ask); the windows labelled A run S1_ARM_A's set and those labelled B S1_ARM_B's. The ramp-up runs arm A's set,
and every flag is removed at the end.

SCHED-AA-001-S2: switches P5's arm at window boundaries inside one harness rep, and reads the server at each.

The measured window is cut into windows of <window s>; their arms go ABBA BAAB ABBA BAAB ... (A: today's kick of every
counted core, the flag file absent; B: the slot's rule, the flag file present; sched_aa_p5.hpp). At every boundary,
in this order: sys.commit_wait_spans, sys.wait_stats, the server's CPU by thread (/proc), sys.meta (the spike's
counters among it), and then the arm of the window that begins is set. From rep2 on
a boundary also carries the reactor CPUs' cpuidle counters (/sys, CPUs 0-7: each state's usage, time, above and below)
and the CPU the WAL writer's thread was last on, sampled every 50 ms since the boundary before, with its context
switches; and the sidecar is pinned by its caller to a CPU outside the server's and the driver's. At measure_start also `SET ASH INTERVAL_MS 100`
(bench/README.md, the last run's sampler) and sys.run_queue_waits; at measure_end also sys.run_queue_waits, sys.ash
and sys.lock_waits. The flag file is absent before the first boundary (the load and the ramp-up run arm A) and
removed at the end.
Usage: sidecar_s2.py <runs dir> <started-after epoch> <port> <measure s> <window s> <out dir> <server binary>"""
import json, os, subprocess, sys, threading, time
from pathlib import Path

OLTPC = Path.home() / "workspaces/db-perf-archive/harness/oltpc/target/release/oltpc"
FLAGS = {"p5": Path.home() / "bench-runs/sched-aa-002/s0/p5.on", "ask": Path.home() / "bench-runs/sched-aa-002/s1/ask.on",
         "yield": Path.home() / "bench-runs/sched-aa-002/s3/yield.on"}
ARM_FLAGS = {a: sorted(x for x in os.environ[f"S1_ARM_{a}"].split(",") if x) for a in "AB"}
assert all(f in FLAGS for v in ARM_FLAGS.values() for f in v), ARM_FLAGS


def set_arm(a):
    for name, path in FLAGS.items():
        if a is not None and name in ARM_FLAGS[a]:
            path.touch()
        else:
            path.unlink(missing_ok=True)
runs, t_after, port, measure, window, out, binary = (Path(sys.argv[1]), float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]),
                                                    int(sys.argv[5]), Path(sys.argv[6]), os.path.realpath(sys.argv[7]))
out.mkdir(parents=True, exist_ok=True)
conn = f"127.0.0.1:{port}:2"
K = measure // window
ARMS = "".join(("ABBA", "BAAB")[b % 2] for b in range((K + 3) // 4))[:K]
EACH = {
    "commit_wait_spans": "SELECT core, span, count, total_us, max_us FROM sys.commit_wait_spans",
    "wait_stats": "SELECT core, event, class, count, total_us, max_us FROM sys.wait_stats",
    "meta": "SELECT section, field, value FROM sys.meta",
}
EDGE = {"run_queue_waits": "SELECT * FROM sys.run_queue_waits"}
END = {
    "ash": "SELECT sample_ts_us, core, session_kind, state, event, class, late FROM sys.ash",
    "lock_waits": "SELECT seq, core, waited_us, unit, mode, outcome, rel_oid FROM sys.lock_waits",
}
set_arm("A")


def sql(q):
    r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", conn, "--q", q], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout, r.stderr


def wait_mark(name, deadline):
    while time.time() < deadline:
        for d in runs.iterdir():
            if d.is_dir() and d.stat().st_mtime >= t_after:
                for m in d.glob(f"*/rep1/marks/{name}"):
                    if m.stat().st_mtime >= t_after:
                        return m
        time.sleep(0.05)
    return None


def server_pid():
    for p in Path("/proc").iterdir():
        if p.name.isdigit():
            try:
                if os.path.realpath(p / "exe") == binary:
                    return int(p.name)
            except OSError:
                pass
    return None


def cpu(pid):
    """utime + stime in clock ticks: the process's, and each thread's by tid with its comm."""
    got = {"threads": {}}
    try:
        for t in (Path("/proc") / str(pid) / "task").iterdir():
            s = (t / "stat").read_text()
            comm = s[s.index("(") + 1:s.rindex(")")]
            f = s[s.rindex(")") + 2:].split()
            got["threads"][t.name] = [comm, int(f[11]) + int(f[12])]
        got["total"] = sum(v[1] for v in got["threads"].values())
    except OSError as e:
        got["error"] = str(e)
    return got


def cpuidle():
    got = {}
    for c in range(8):
        d = Path(f"/sys/devices/system/cpu/cpu{c}/cpuidle")
        got[str(c)] = {(s / "name").read_text().strip(): [int((s / f).read_text()) for f in ("usage", "time", "above", "below")]
                       for s in sorted(d.glob("state*"))}
    return got


WRITER = {"tid": None, "seen": {}, "stop": False}


def writer_sampler():
    """The CPU the WAL writer's thread last ran on (/proc stat field 39), every 50 ms."""
    while not WRITER["stop"]:
        try:
            if WRITER["tid"] is None:
                for t in (Path("/proc") / str(pid) / "task").iterdir():
                    if (t / "comm").read_text().strip() == "kds-wal-writer":
                        WRITER["tid"] = t.name
            s = (Path("/proc") / str(pid) / "task" / WRITER["tid"] / "stat").read_text()
            cpu_no = s[s.rindex(")") + 2:].split()[36]
            WRITER["seen"][cpu_no] = WRITER["seen"].get(cpu_no, 0) + 1
        except (OSError, TypeError):
            pass
        time.sleep(0.05)


def writer_switches():
    try:
        st = (Path("/proc") / str(pid) / "task" / WRITER["tid"] / "status").read_text()
        return {l.split(":")[0]: int(l.split(":")[1]) for l in st.splitlines() if "ctxt_switches" in l}
    except (OSError, TypeError):
        return {}


def boundary(i, views):
    b = {"i": i, "wall_before": time.time(), "mono_before": time.monotonic(), "views": {}}
    b["cpuidle"] = cpuidle()
    b["writer_cpu_seen"], WRITER["seen"] = WRITER["seen"], {}
    b["writer_switches"] = writer_switches()
    for name, q in views.items():
        if name == "meta":
            b["cpu"] = cpu(pid)
            b["cpu_wall"] = time.time()
        t = time.time()
        rc, o, e = sql(q)
        (out / f"b{i:02d}_{name}.txt").write_text(o)
        b["views"][name] = {"rc": rc, "rows": sum(1 for l in o.splitlines() if l.startswith("[")), "wall": t, "s": round(time.time() - t, 3),
                            "stderr": e[-200:]}
    b["meta_wall"] = b["views"]["meta"]["wall"]
    if i < K:
        set_arm(ARMS[i])
        b["arm_set"] = ARMS[i]
    else:
        set_arm(None)
    b["wall_after"] = time.time()
    b["mono_after"] = time.monotonic()
    return b


summary = {"arm_flags": ARM_FLAGS, "window_s": window, "windows": K, "arms": ARMS, "clk_tck": os.sysconf("SC_CLK_TCK"), "binary": binary, "boundaries": []}
m = wait_mark("measure_start", time.time() + 3600)
if m is None:
    sys.exit("no measure_start mark")
t0 = time.time()
pid = server_pid()
summary["pid"] = pid
threading.Thread(target=writer_sampler, daemon=True).start()
time.sleep(0.12)
summary["measure_start_mark"] = {"path": str(m), "mtime": m.stat().st_mtime, "seen": t0}
rc, o, e = sql("SET ASH INTERVAL_MS 100")
summary["set_ash"] = {"rc": rc, "out": o.strip()[-200:], "stderr": e[-200:]}
summary["boundaries"].append(boundary(0, {**EDGE, **EACH}))
for i in range(1, K):
    d = t0 + i * window - time.time()
    if d > 0:
        time.sleep(d)
    summary["boundaries"].append(boundary(i, EACH))
    (out / "sidecar_s2.json").write_text(json.dumps(summary, indent=1))
m = wait_mark("measure_end", t0 + measure + 60)
summary["measure_end_mark"] = {"path": str(m), "mtime": m.stat().st_mtime if m else None, "seen": time.time()}
summary["boundaries"].append(boundary(K, {**EDGE, **EACH, **END}))
WRITER["stop"] = True
(out / "sidecar_s2.json").write_text(json.dumps(summary, indent=1))
print(json.dumps({"windows": K, "arms": ARMS, "pid": pid, "set_ash": summary["set_ash"]["out"],
                  "end_rows": {k: v["rows"] for k, v in summary["boundaries"][-1]["views"].items()},
                  "read_s_max": max(sum(v["s"] for v in b["views"].values()) for b in summary["boundaries"][1:-1])}))
