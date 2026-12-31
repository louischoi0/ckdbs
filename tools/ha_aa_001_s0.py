#!/usr/bin/env python3
"""HA-AA-001-S0: how fast one core replays the log C02 writes (H3), and what a
crash mount costs at the same rate (H5's first reading).

    ha_aa_001_s0.py --server BIN --driver OLTPC --probe SYNCBENCH --work DIR --port P
                    [--rampup 30] [--measure 240] --out OUT.json

One primary (cores 8, CPUs 0-7) under the perf archive's C02 (1 warehouse, 16
terminals, templates only-dlw, driver on CPUs 8-11) with `archive_dir` set:
  1. load, then a path B backup, then C02; the log written in the window is read
     from `wal_append_lsn` at its two ends;
  2. `kill -9` at the window's end and one mount of the crashed volume;
  3. three restores of the backup through the archive, `--restore-target latest
     --restore-only`: warm (the page cache as it is), cold (the backup and the
     archive evicted), and small (8,192 frames, 64 MiB). Each reports the
     phases of its own recovery line;
  4. the driver's consistency checks on the first restored volume.
Nothing here is a commit's loss: no drill is run (S4's).
"""
import argparse, json, os, re, shutil, signal, subprocess, sys, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sys_meta  # noqa: E402
from ckdbs_cli import ServerConnection  # noqa: E402
from kds_backup import fields  # noqa: E402

KINDS = ",".join(["oc_warehouse=BTREE", "oc_district=BTREE", "oc_customer=BTREE", "oc_history=HEAP",
                  "oc_new_order=BTREE", "oc_orders=BTREE", "oc_order_line=BTREE", "oc_item=BTREE",
                  "oc_stock=BTREE"])
LINE = re.compile(r"(\d+) records scanned, (\d+) committed, (\d+) aborted, (\d+) rolled back; redo applied "
                  r"(\d+), skipped (\d+), healed (\d+).*?undo wrote (\d+) compensation.*?analysis (\d+)us, "
                  r"redo (\d+)us, high-water (\d+)us, undo (\d+)us")
SEG = 64 << 20


def conf(root, port, frames, archive=None):
    os.makedirs(root, exist_ok=True)
    lines = [f"data_file = {root}/kds.db", f"wal_dir = {root}/wal", f"log_dir = {root}", "log_file = kds.log",
             "listen_address = 127.0.0.1", f"port = {port}", f"buffer_pool_frames = {frames}",
             "durability = group", "cores = 8", "reactor_cpus = 0,1,2,3,4,5,6,7",
             "checkpoint_spread_percent = 90", "disk_queue = ring"]
    if archive:
        lines.append(f"archive_dir = {archive}")
    path = f"{root}/kds.conf"
    with open(path, "w") as f:
        f.write("\n".join(lines) + "\n")
    return path


def start(binary, cfg, port):
    t0 = time.monotonic()
    p = subprocess.Popen(["taskset", "-c", "0-7", binary, "--config", cfg],
                         stdout=open(cfg + ".out", "a"), stderr=subprocess.STDOUT)
    while time.monotonic() - t0 < 300:
        if p.poll() is not None:
            raise SystemExit(open(cfg + ".out").read()[-2000:])
        try:
            if ServerConnection("127.0.0.1", port, timeout=5).send_command("PING").startswith(("OK", "PONG")):
                return p, time.monotonic() - t0
        except OSError:
            time.sleep(0.02)
    raise SystemExit("no answer in 300 s")


def meta(port):
    return sys_meta.from_text(ServerConnection("127.0.0.1", port, timeout=30).send_command("SHOW META"))


def recovery(root):
    found = LINE.findall(open(f"{root}/kds.log", errors="replace").read())
    if not found:
        return None
    k = ["records", "committed", "aborted", "losers", "applied", "skipped", "healed", "compensations",
         "analysis_us", "redo_us", "high_water_us", "undo_us"]
    return dict(zip(k, map(int, found[-1])))


def evict(root):
    for base, _, names in os.walk(root):
        for n in names:
            fd = os.open(os.path.join(base, n), os.O_RDONLY)
            os.fsync(fd)
            os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
            os.close(fd)


def size(root):
    return sum(os.stat(os.path.join(b, n)).st_blocks * 512 for b, _, ns in os.walk(root) for n in ns)


def main():
    ap = argparse.ArgumentParser()
    for a in ("server", "driver", "probe", "work", "out"):
        ap.add_argument("--" + a, required=True)
    ap.add_argument("--port", type=int, required=True)
    ap.add_argument("--rampup", type=int, default=30)
    ap.add_argument("--measure", type=int, default=240)
    a = ap.parse_args()
    w = os.path.abspath(a.work)
    shutil.rmtree(w, ignore_errors=True)
    os.makedirs(f"{w}/archive")
    out = {"load_avg": open("/proc/loadavg").read().strip(),
           "building": subprocess.run(["pgrep", "-c", "-f", "cc1plus|cmake --build|ctest"],
                                      capture_output=True, text=True).stdout.strip()}
    probe = subprocess.run(["taskset", "-c", "0-7", a.probe, w, "2", "4096", "200", "one"],
                           capture_output=True, text=True)
    for l in probe.stdout.splitlines():
        if '"hist"' in l:
            o = json.loads(l)
            out["probe_syncs_per_s"] = sum(o["hist"]) / (o["t1"] - o["t0"])
    src = f"{w}/src"
    cfg = conf(src, a.port, 131072, f"{w}/archive")
    conn = f"127.0.0.1:{a.port}:2"
    p, _ = start(a.server, cfg, a.port)
    subprocess.run([a.driver, "load", "--engine", "kds", "--conn", conn, "--warehouses", "1", "--threads", "4",
                    "--seed", "1", "--kinds", KINDS, "--out", f"{w}/load.json"], check=True)
    # A restart publishes an anchor past the load, so the replay is C02's log alone.
    p.send_signal(signal.SIGTERM); p.wait()
    p, _ = start(a.server, cfg, a.port)
    c = ServerConnection("127.0.0.1", a.port, timeout=120)
    bdir = f"{w}/backup"
    t0 = time.monotonic()
    for sql, wait in ((f"BACKUP START 's0'", None), (f"BACKUP COPY TO '{bdir}'", "copying"),
                      (f"BACKUP STOP TO '{bdir}'", "state")):
        r = c.send_command(sql)
        assert r.startswith("OK"), r
        while wait:
            s = fields(c.send_command("BACKUP STATUS"))
            if (wait == "copying" and s.get("copying") == "0") or (wait == "state" and s.get("state") == "idle"):
                assert wait == "copying" or s.get("last_outcome") == "done", s
                break
            time.sleep(0.1)
    out["backup_s"] = time.monotonic() - t0
    drv = subprocess.Popen(["taskset", "-c", "8-11", a.driver, "run", "--engine", "kds", "--conn", conn,
                            "--warehouses", "1", "--terminals", "16", "--rampup", str(a.rampup), "--measure",
                            str(a.measure + 30), "--seed", "2", "--templates", "only-dlw", "--out",
                            f"{w}/driver.json"], stdout=open(f"{w}/driver.out", "w"), stderr=subprocess.STDOUT)
    time.sleep(a.rampup)
    m0, t0 = meta(a.port), time.monotonic()
    time.sleep(a.measure)
    m1, t1 = meta(a.port), time.monotonic()
    keep = ("wal_append_lsn", "wal_archived", "wal_archive_lag_segments", "wal_archive_failures",
            "wal_first_segment", "wal_rolls", "checkpoint_log_since_mark")
    out["meta"] = [{k: m.get(k) for k in keep} for m in (m0, m1)]
    out["window_s"] = t1 - t0
    # The crash, inside the load, so losers are open.
    subprocess.run(["pkill", "-9", "-f", f"{a.server} --config {cfg}"])
    p.wait()
    drv.kill(); drv.wait()
    out["log_bytes"] = int(m1["wal_append_lsn"]) - int(m0["wal_append_lsn"])
    out["archived_segments"] = len(os.listdir(f"{w}/archive"))
    p, ready = start(a.server, conf(src, a.port, 131072), a.port)
    out["crash_mount"] = {"ready_s": ready, **(recovery(src) or {})}
    p.send_signal(signal.SIGTERM); p.wait()
    shutil.rmtree(src)
    out["restores"] = []
    for name, frames in (("warm", 131072), ("cold", 131072), ("small", 8192)):
        root = f"{w}/r-{name}"
        rc = conf(root, a.port, frames)
        if name == "cold":
            evict(f"{w}/archive"); evict(bdir)
        t0 = time.monotonic()
        r = subprocess.run(["taskset", "-c", "0-7", a.server, "--config", rc, "--restore-from", bdir,
                            "--restore-archive", f"{w}/archive", "--restore-target", "latest",
                            "--restore-only"], capture_output=True, text=True)
        wall = time.monotonic() - t0
        if r.returncode != 0:
            out["restores"].append({"cell": name, "failed": (r.stdout + r.stderr)[-2000:]})
            break
        m = re.search(r"laid out: lsn (\d+) \.\. (\d+).*segments to (\d+)", r.stdout)
        end = (int(m.group(3)) + 1) * SEG
        cell = {"cell": name, "frames": frames, "wall_s": wall, "start_lsn": int(m.group(1)),
                "log_bytes": end - int(m.group(1)), **(recovery(root) or {})}
        out["restores"].append(cell)
        if name == "warm":
            p, _ = start(a.server, conf(root, a.port, frames), a.port)
            subprocess.run([a.driver, "check", "--engine", "kds", "--conn", conn, "--warehouses", "1", "--out",
                            f"{w}/checks.json"])
            out["checks"] = json.load(open(f"{w}/checks.json"))
            p.send_signal(signal.SIGTERM); p.wait()
        shutil.rmtree(root)
    json.dump(out, open(a.out, "w"), indent=1)


if __name__ == "__main__":
    main()
