#!/usr/bin/env python3
"""WAL-AB-002-S2 (copied from WAL-AB-001-S3's, adapted): one end-to-end run of the body pool in a server built with
-DKDS_WAL_SEGMENT_POOL=ON, two cores, on a file system that answers FIEMAP.

  smoke.py <kds_server> [cores]

Loads until the log's pool has handed out bodies, kills the server (SIGKILL of
the pid this script started), restarts it on the same files, and checks: no
pool file after the open (P1), every acknowledged row present (durability =
group), the mount's report; then a clean stop and a third start. Not a
measurement: no timing here is a result."""
import glob, json, os, shutil, subprocess, sys, time

TOOLS = "/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-ab-002/tools"
sys.path.insert(0, TOOLS)
import kwp  # noqa: E402

D = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(D, "data")
PORT = 47641
BIN = sys.argv[1]
CORES = int(sys.argv[2]) if len(sys.argv) > 2 else 2
BATCH = 500


def start():
    conf = os.path.join(DATA, "smoke.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {DATA}/smoke.db\nport = {PORT}\ncores = {CORES}\n"
                f"durability = group\nbuffer_pool_frames = 65536\n"
                f"checkpoint_interval_ms = 500\n"
                f"log_file = smoke.log\nlog_dir = {DATA}\nlog_level = warn\n")
    err = open(os.path.join(DATA, "smoke.stderr"), "a")
    proc = subprocess.Popen([BIN, "--config", conf], stdout=err, stderr=subprocess.STDOUT)
    deadline = time.time() + 120
    while True:
        try:
            kwp.Connection("127.0.0.1", PORT, timeout=300).close()
            return proc
        except OSError:
            if time.time() > deadline or proc.poll() is not None:
                raise SystemExit("the server did not listen; see smoke.stderr")
            time.sleep(0.1)


MISSING = [0]  # sessions whose meta lacked the pool block (R7: must stay 0)
def meta1():
    c = kwp.Connection("127.0.0.1", PORT, timeout=300)
    try:
        f, rows, _, _ = c.execute("SELECT * FROM sys.meta")
    finally:
        c.close()
    return {kwp.render_value(f[1], r[1]): kwp.render_value(f[2], r[2]) for r in rows}


def meta():
    """sys.meta from whichever core the session lands on: since WAL-AB-002-S2
    every core prints the pool's counts; a session that does not is counted.
    The recovery and recycling fields are still core 0's, so a reading that
    needs them retries."""
    for _ in range(64):
        m = meta1()
        if "wal_pool_taken" not in m:
            MISSING[0] += 1
        if "wal_pool_taken" in m and "wal_segments_removed" in m:
            return m
    raise SystemExit("no session reached core 0's meta block")


def every_core():
    """32 sessions: how many printed the pool block, and the distinct taken values."""
    seen, taken = 0, set()
    for _ in range(32):
        m = meta1()
        if "wal_pool_taken" in m:
            seen += 1
            taken.add(m["wal_pool_taken"])
    return {"sessions": 32, "printed_pool": seen, "taken_values": sorted(taken)}


def pool(m):
    keys = ["wal_first_segment", "wal_segments_removed", "wal_remove_failures"] + \
           ["wal_pool_" + k for k in ("pooled", "taken", "read", "built", "refused", "overflow", "held")]
    return {k: m.get(k) for k in keys}


def bodies():
    return sorted(os.path.basename(p) for p in glob.glob(DATA + "/smoke.db.wal/*.body"))


def count(c):
    f, rows, _, _ = c.execute("SELECT COUNT(*) FROM t")
    return int(kwp.render_value(f[0], rows[0][0]))


def load(c, first, until):
    """Inserts batches from id `first` until `until(meta)`; returns the next id."""
    nxt, t0 = first, time.time()
    while True:
        for _ in range(200):
            vals = ",".join("(%d,%d,%d)" % (i, i * 7, i * 13) for i in range(nxt, nxt + BATCH))
            c.execute(f"INSERT INTO t VALUES {vals}")
            nxt += BATCH
        m = meta()
        if until(m):
            return nxt, m
        if time.time() - t0 > 240:
            raise SystemExit("240 s of load and the condition never held: " + json.dumps(pool(m)))


import atexit
STARTED = []
_start = start
def start():
    p = _start()
    STARTED.append(p)
    return p
def _reap():
    for p in STARTED:
        if p.poll() is None:
            p.kill()
atexit.register(_reap)

out = {"binary": BIN, "cores": CORES}
shutil.rmtree(DATA, ignore_errors=True)
os.makedirs(DATA)

proc = start()
c = kwp.Connection("127.0.0.1", PORT, timeout=300)
c.execute("CREATE TABLE t (id int64 PRIMARY KEY, a int64, b int64)")
# At one core the mount's policy pools nothing: the load ends on segments
# removed, and the run checks that no count of the pool moved.
POOLS = CORES > 1
done = (lambda m: int(m["wal_pool_taken"]) >= 3) if POOLS else \
       (lambda m: int(m["wal_segments_removed"]) >= 3)
acked, m = load(c, 1, done)
if not POOLS:
    quiet = all(m["wal_pool_" + k] == "0" for k in ("pooled", "taken", "read", "refused", "overflow", "held"))
    out["one_core"] = {"meta": pool(m), "pool_files": bodies(), "no_pool_count_moved": quiet}
    proc.terminate()
    proc.wait(120)
    out["ok"] = quiet and not out["one_core"]["pool_files"]
    print(json.dumps(out, indent=1))
    shutil.rmtree(DATA, ignore_errors=True)
    sys.exit(0 if out["ok"] else 1)
out["run1"] = {"rows_acknowledged": acked - 1, "meta": pool(m), "pool_files": bodies(),
               "every_core": every_core()}
read_ok = 0 < int(m["wal_pool_read"]) <= int(m["wal_pool_taken"])
proc.kill()
proc.wait()
out["after_kill"] = {"pool_files": bodies()}

proc = start()
c = kwp.Connection("127.0.0.1", PORT, timeout=300)
m = meta()
n = count(c)
out["run2"] = {"pool_files_after_open": bodies(), "rows": n,
               "recovery": {k: v for k, v in m.items() if k.startswith("recovery_")},
               "meta": pool(m)}
ok = (not out["run2"]["pool_files_after_open"]) and (acked - 1 <= n <= acked - 1 + BATCH)
acked2, m = load(c, n + 1000000, lambda m: int(m["wal_pool_taken"]) >= 1)
out["run2"]["meta_after_load"] = pool(m)
rows2 = count(c)
c.close()
proc.terminate()
proc.wait(120)
out["after_clean_stop"] = {"pool_files": bodies()}

proc = start()
c = kwp.Connection("127.0.0.1", PORT, timeout=300)
m = meta()
n3 = count(c)
out["run3"] = {"pool_files_after_open": bodies(), "rows": n3, "rows_before_stop": rows2,
               "recovery": {k: v for k, v in m.items() if k.startswith("recovery_")},
               "meta": pool(m)}
ok = ok and n3 == rows2 and not out["run3"]["pool_files_after_open"]
ec = out["run1"]["every_core"]
ok = ok and read_ok and ec["printed_pool"] == ec["sessions"] and MISSING[0] == 0
out["sessions_without_pool_block"] = MISSING[0]
c.close()
proc.terminate()
proc.wait(120)
out["ok"] = ok
print(json.dumps(out, indent=1))
shutil.rmtree(DATA, ignore_errors=True)
sys.exit(0 if ok else 1)
