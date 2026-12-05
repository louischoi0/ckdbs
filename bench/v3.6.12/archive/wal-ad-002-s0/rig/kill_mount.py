#!/usr/bin/env python3
"""WAL-AD-002-S0, H3: kill -9 under C02's load at a given checkpoint_interval_ms and 8 cores, time the mount,
then run the archive's consistency checks (R6). Uses the archive's config, base and driver; kills only the pid
this script started. Usage: kill_mount.py <config id> <out dir> <kill after s>"""
import json, os, signal, subprocess, sys, time
from pathlib import Path

ARCH = Path.home() / "workspaces" / "db-perf-archive"
OLTPC = ARCH / "harness" / "oltpc" / "target" / "release" / "oltpc"
cid, out, kill_after = sys.argv[1], Path(sys.argv[2]), int(sys.argv[3])
cfg = json.load(open(ARCH / "configs" / f"{cid}.json"))
par = {p["name"]: p["value"] for p in cfg["parameters"]}
port = cfg["container"]["port"]
conn = f"127.0.0.1:{port}:{ {'strict': 1, 'group': 2, 'relaxed': 3}[par.get('durability', 'group')] }"
base = Path.home() / "bench-runs" / "dpa" / "base" / f"{cid}-W1"
data = out / "data"
unit = f"wal-ad-002-kill-{cid.lower()}"
out.mkdir(parents=True, exist_ok=True)
log = open(out / "kill_mount.log", "a")


def say(m):
    line = f"{time.strftime('%H:%M:%S', time.gmtime())} {m}"
    print(line, flush=True)
    log.write(line + "\n"); log.flush()
    (out / "progress").write_text(line + "\n")


def unshare(*cmd):
    subprocess.run(["podman", "unshare", *cmd], check=True)


def start():
    lines = [f"data_file = {data}/kds.db", f"log_dir = {data}", "log_file = kds.log", "listen_address = 127.0.0.1", f"port = {port}"]
    (data / "kds.conf").write_text("\n".join(lines + [f"{k} = {v}" for k, v in par.items()]) + "\n")
    subprocess.run(["systemctl", "--user", "stop", f"{unit}.scope"], capture_output=True)
    t0 = time.monotonic()
    p = subprocess.Popen(["systemd-run", "--user", "--scope", "--collect", "--unit", unit, "-p", f"MemoryMax={cfg['container']['memory_limit_gib']}G",
                          "taskset", "-c", cfg["container"]["cpuset"], os.path.expanduser(cfg["binary"]), "--config", str(data / "kds.conf")],
                         stdout=open(data / "stdout.log", "a"), stderr=subprocess.STDOUT)
    while time.monotonic() - t0 < 600:
        r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", conn, "--q", "SELECT name FROM sys.wait_event_names"], capture_output=True)
        if r.returncode == 0:
            return p, time.monotonic() - t0
        if p.poll() is not None:
            raise SystemExit("server exited:\n" + (data / "stdout.log").read_text()[-3000:])
        time.sleep(0.05)
    raise SystemExit("server not ready in 600 s")


def sql(q, name):
    r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", conn, "--q", q], capture_output=True, text=True)
    (out / name).write_text(r.stdout + r.stderr)


def logbytes():
    # The log's segments live under <data_file>.wal/ (S0 read only the top level, and so 0).
    return sum(f.stat().st_size for f in (data / "kds.db.wal").rglob("*") if f.is_file())


if data.exists():
    unshare("rm", "-rf", str(data))
unshare("cp", "-a", "--reflink=auto", str(base), str(data))
p, t_first = start()
say(f"{cid}: first start ready in {t_first:.2f} s, pid {p.pid} ({Path(f'/proc/{p.pid}/comm').read_text().strip()})")
drv = subprocess.Popen(["taskset", "-c", cfg["container"]["driver_cpus"], str(OLTPC), "run", "--engine", "kds", "--conn", conn, "--warehouses", "1",
                        "--terminals", "16", "--rampup", "0", "--measure", str(kill_after + 120), "--seed", "7", "--templates", cfg.get("templates", "off"),
                        "--out", str(out / "driver_killed.json")], stdout=open(out / "driver.log", "w"), stderr=subprocess.STDOUT)
t_load = time.monotonic()
while time.monotonic() - t_load < kill_after:
    time.sleep(5)
    say(f"{cid}: under load {time.monotonic() - t_load:.0f} s of {kill_after}")
    if drv.poll() is not None:
        raise SystemExit("driver ended before the kill: " + (out / "driver.log").read_text()[-2000:])
sql("SELECT * FROM sys.meta", "meta_before_kill.txt")
sql("SELECT * FROM sys.checkpoints", "checkpoints_before_kill.txt")
assert Path(f"/proc/{p.pid}/comm").read_text().strip().startswith("kds_server"), "pid is not this run's kds_server"
os.kill(p.pid, signal.SIGKILL)
t_kill = time.monotonic() - t_load
p.wait()
drv.kill(); drv.wait()
size = {f.name: f.stat().st_size for f in sorted(data.iterdir()) if f.is_file()}
say(f"{cid}: kill -9 at {t_kill:.1f} s of load; log files {logbytes() / 2**20:.1f} MiB; files {size}")
subprocess.run(["systemctl", "--user", "stop", f"{unit}.scope"], capture_output=True)
p2, t_mount = start()
say(f"{cid}: mount after kill -9 ready in {t_mount:.2f} s (start to accepting)")
sql("SELECT * FROM sys.meta", "meta_after_mount.txt")
r = subprocess.run(["taskset", "-c", cfg["container"]["driver_cpus"], str(OLTPC), "check", "--engine", "kds", "--conn", conn, "--warehouses", "1",
                    "--out", str(out / "checks.json")], capture_output=True, text=True)
checks = json.load(open(out / "checks.json")) if (out / "checks.json").exists() else []
ok = r.returncode == 0 and checks and all(x["ok"] for x in checks)
subprocess.run(["systemctl", "--user", "stop", f"{unit}.scope"], capture_output=True)
p2.wait(timeout=60)
res = {"config": cid, "checkpoint_interval_ms": par.get("checkpoint_interval_ms"), "first_start_s": t_first, "kill_after_load_s": t_kill,
       "log_bytes_at_kill": logbytes(), "files_at_kill": size, "mount_s": t_mount, "checks_ok": bool(ok), "checks": checks}
(out / "kill_mount.json").write_text(json.dumps(res, indent=1))
say(f"{cid}: checks {'pass' if ok else 'FAIL'}; done")
sys.exit(0 if ok else 3)
