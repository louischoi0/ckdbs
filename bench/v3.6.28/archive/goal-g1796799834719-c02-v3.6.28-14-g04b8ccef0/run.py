#!/usr/bin/env python3
"""Goal run G1796789916324: C02 cells (1 warehouse, 16 terminals), DEV-ASIS (data and WAL on the host NVMe),
archive oltpc (stock or this run's patched copy). Adapted from ~/bench-runs/tmpl-aa-001-close/run.py.
usage: run.py load
       run.py run --arms a,b,c [--rep N] [--rampup S --measure S --idle S]
arms.json: {name: {"bin": path, "oltpc": path, "templates": mode, "drv": [extra driver args], "conf": {key: value}}}"""
import argparse, collections, json, os, shutil, subprocess, threading, time
from pathlib import Path

R = Path.home() / "bench-runs" / "g1796799834719"
ARCH = Path.home() / "workspaces" / "db-perf-archive"
PORT = 15743
SRV_CPUS, DRV_CPUS, COL_CPUS = "0-7", "8-11", "12"
PROG = R / "progress.txt"
BASE = Path.home() / "bench-runs" / "g1796789916324" / "base"  # the data set the previous run loaded (W=1), copied per cell, never written
cfg = json.load(open(ARCH / "configs" / "KDS-v3.6.28-AA.json"))
KINDS = ",".join(f"{t['name']}={t['kind']}" for t in cfg["logical"]["tables"] if t["kind"] in ("HEAP", "BTREE"))
CONN = f"127.0.0.1:{PORT}:2"  # durability group
ARMS = json.load(open(R / "arms.json"))


def prog(msg):
    line = f"{time.strftime('%H:%M:%S')} {msg}"
    print(line, flush=True)
    with open(PROG, "a") as f:
        f.write(line + "\n")


def sh(*cmd, check=True, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    if check and r.returncode != 0:
        raise SystemExit(f"{' '.join(map(str, cmd))}\n{r.stdout}\n{r.stderr}")
    return r.stdout.strip()


def conf(data_dir, wal_dir, over):
    params = {p["name"]: p["value"] for p in cfg["parameters"]}
    params.update(over or {})
    lines = [f"data_file = {data_dir}/kds.db", f"wal_dir = {wal_dir}", f"log_dir = {data_dir}", "log_file = kds.log",
             "listen_address = 127.0.0.1", f"port = {PORT}", "ash_interval_ms = 100"]
    lines += [f"{k} = {v}" for k, v in params.items()]
    return "\n".join(lines) + "\n"


class Server:
    def __init__(self, binary, oltpc, data_dir, wal_dir, over=None):
        self.unit = "g17967998-c02"
        self.oltpc = oltpc
        self.data_dir = Path(data_dir)
        (self.data_dir / "kds.conf").write_text(conf(self.data_dir, wal_dir, over))
        sh("systemctl", "--user", "stop", f"{self.unit}.scope", check=False)
        self.proc = subprocess.Popen(["systemd-run", "--user", "--scope", "--collect", "--unit", self.unit, "-p", "MemoryMax=8G",
                                      "taskset", "-c", SRV_CPUS, str(binary), "--config", str(self.data_dir / "kds.conf")],
                                     stdout=open(self.data_dir / "stdout.log", "a"), stderr=subprocess.STDOUT)
        for _ in range(180):
            r = subprocess.run([str(oltpc), "sql", "--engine", "kds", "--conn", CONN, "--q", "SELECT name FROM sys.wait_event_names"], capture_output=True)
            if r.returncode == 0:
                return
            if self.proc.poll() is not None:
                break
            time.sleep(1)
        raise SystemExit("server did not start:\n" + (self.data_dir / "stdout.log").read_text()[-2000:])

    def cgroup(self):
        u = os.getuid()
        return f"/sys/fs/cgroup/user.slice/user-{u}.slice/user@{u}.service/app.slice/{self.unit}.scope"

    def stop(self):
        sh("systemctl", "--user", "stop", f"{self.unit}.scope", check=False)
        try:
            self.proc.wait(timeout=90)
        except subprocess.TimeoutExpired:
            self.proc.kill()


def load(arm):
    a = ARMS[arm]
    base = R / "base"
    if base.exists():
        shutil.rmtree(base)
    (base / "wal").mkdir(parents=True)
    prog(f"load W=1 with arm {arm}")
    s = Server(a["bin"], a["oltpc"], base, base / "wal")
    try:
        sh(str(a["oltpc"]), "load", "--engine", "kds", "--conn", CONN, "--warehouses", "1", "--threads", "4", "--seed", "1",
           "--kinds", KINDS, "--out", str(base / "load.json"))
        time.sleep(17)
    finally:
        s.stop()
    prog(f"load done: {sh('du', '-sh', str(base))}")


class CpuSampler(threading.Thread):
    def __init__(self, cg):
        super().__init__(daemon=True)
        self.cg, self.pts, self.stop_ev = cg, [], threading.Event()

    def run(self):
        while not self.stop_ev.is_set():
            try:
                t = time.time_ns()
                for l in open(self.cg + "/cpu.stat"):
                    if l.startswith("usage_usec"):
                        self.pts.append((t, int(l.split()[1])))
            except OSError:
                pass
            self.stop_ev.wait(0.5)

    def at(self, ns):
        p = self.pts
        for i in range(1, len(p)):
            if p[i][0] >= ns:
                (t0, u0), (t1, u1) = p[i - 1], p[i]
                return u0 + (u1 - u0) * (ns - t0) / max(1, t1 - t0)
        return p[-1][1]


def cell(arm, rep, rampup, measure, tag, terminals=16, idle=45):
    a = ARMS[arm]
    oltpc = a["oltpc"]
    out = R / "runs" / tag
    if out.exists():
        shutil.rmtree(out)
    out.mkdir(parents=True)
    data = out / "data"
    data.mkdir()
    wal = data / "wal"
    rl = "--reflink=" + a.get("reflink", "never")
    sh("cp", rl, str(BASE / "kds.db"), str(data / "kds.db"))
    sh("cp", "-a", rl, str(BASE / "wal"), str(wal))
    sh("sync", "-f", str(data))
    time.sleep(idle)
    host = {"loadavg": os.getloadavg(), "kds_servers": sh("bash", "-c", "pgrep -c kds_server || true"),
            "cc1plus": sh("bash", "-c", "pgrep -c cc1plus || true"), "oltpc": sh("bash", "-c", "pgrep -c oltpc || true")}
    json.dump(host, open(out / "host.json", "w"))
    s = Server(a["bin"], oltpc, data, wal, a.get("conf"))
    cpu = None
    try:
        marks = out / "marks"
        marks.mkdir()
        cpu = CpuSampler(s.cgroup())
        cpu.start()
        col = subprocess.Popen(["taskset", "-c", COL_CPUS, str(oltpc), "collect", "--engine", "kds", "--conn", CONN, "--cgroup", s.cgroup(),
                                "--device", "nvme0n1", "--mark-dir", str(marks), "--timeout", str(rampup + measure + 300), "--out", str(out / "collect.json")],
                               stdout=open(out / "collect.out", "w"), stderr=subprocess.STDOUT)
        prog(f"{tag}: run {rampup}+{measure}s load {host['loadavg'][0]:.2f}")
        with open(out / "driver.out", "w") as lg:
            d = subprocess.run(["taskset", "-c", DRV_CPUS, str(oltpc), "run", "--engine", "kds", "--conn", CONN, "--warehouses", "1", "--terminals", str(terminals),
                                "--rampup", str(rampup), "--measure", str(measure), "--seed", str(1 + rep), "--mark-dir", str(marks),
                                "--templates", a["templates"], *a.get("drv", []), "--out", str(out / "driver.json")], stdout=lg, stderr=subprocess.STDOUT)
        if d.returncode != 0:
            prog(f"{tag}: DRIVER FAILED: " + (out / "driver.out").read_text()[-600:].replace("\n", " | "))
            return
        try:
            col.wait(timeout=180)
        except subprocess.TimeoutExpired:
            col.kill()
        drv = json.load(open(out / "driver.json"))
        w0, w1 = drv["window"]["start_unix_ns"], drv["window"]["end_unix_ns"]
        cpu_us = cpu.at(w1) - cpu.at(w0)
        json.dump({"server_cpu_us": cpu_us}, open(out / "cpu.json", "w"))
        r = sh(str(oltpc), "sql", "--engine", "kds", "--conn", CONN, "--q", "SELECT event, class, state FROM sys.ash", check=False)
        cnt = collections.Counter()
        for ln in r.splitlines():
            try:
                cnt[json.dumps(json.loads(ln))] += 1
            except ValueError:
                continue
        (out / "ash.json").write_text(json.dumps([[json.loads(k), v] for k, v in cnt.most_common()]))
        try:  # every core's sys.meta: the per-kind log counters are the session's core's
            cores = {}
            for _ in range(96):
                rr = sh(str(oltpc), "sql", "--engine", "kds", "--conn", CONN, "--q", "SELECT * FROM sys.meta", check=False)
                m = {}
                for ln in rr.splitlines():
                    try:
                        row = json.loads(ln)
                        m[row[0] + "." + row[1]] = row[2]
                    except (ValueError, IndexError, TypeError):
                        continue
                if "volume.core" in m:
                    cores.setdefault(str(m["volume.core"]), m)
                if len(cores) >= 8:
                    break
            json.dump(cores, open(out / "meta_all.json", "w"))
        except Exception as ex:  # noqa
            prog(f"{tag}: meta census failed: {ex}")
        ck = subprocess.run(["taskset", "-c", DRV_CPUS, str(oltpc), "check", "--engine", "kds", "--conn", CONN, "--warehouses", "1", "--out", str(out / "checks.json")],
                            capture_output=True, text=True)
        tot = sum(v["commits"] for v in drv["tx"].values())
        tps = tot / measure
        ab = drv["aborts"]
        per = lambda n: n / max(1, tot) * 1e4
        fail = drv.get("failed", 0)
        rt = sum(1 for v in drv["tx"].values() if v.get("rt90_ok") is False)
        score = tps * max(0, 1 - 0.02 * per(fail)) * max(0, 1 - 0.01 * per(ab.get("deadlock", 0))) * \
            max(0, 1 - 0.002 * per(ab.get("serialization", 0) + ab.get("lock_timeout", 0) + ab.get("other", 0))) * max(0, 1 - 0.1 * rt)
        try:
            checks = json.load(open(out / "checks.json"))
            okc = all(c["ok"] for c in checks)
        except Exception as ex:  # noqa
            okc = f"check failed rc={ck.returncode}"
        lat = " ".join(f"{k[:2]}:{v['p50_ms']:.1f}/{v['p90_ms']:.1f}/{v['p99_ms']:.0f}" for k, v in sorted(drv["tx"].items()))
        prog(f"{tag}: TPS {tps:,.0f} score {score:,.0f} NOPM {drv['throughput']['nopm']:,.0f} cpu/tx {cpu_us / max(1, tot):.0f}us aborts {ab} failed {fail} rt90fail {rt} checks_ok {okc} | p50/p90/p99 {lat}")
        json.dump({"arm": arm, "rep": rep, "tps": tps, "score": score, "nopm": drv["throughput"]["nopm"], "cpu_us_tx": cpu_us / max(1, tot), "aborts": ab,
                   "failed": fail, "rt90_fail": rt, "checks_ok": okc, "tx": drv["tx"], "host": host, "terminals": terminals, "measure_s": measure}, open(out / "summary.json", "w"))
    finally:
        if cpu:
            cpu.stop_ev.set()
        s.stop()
        if (data / "kds.log").exists():
            shutil.copy2(data / "kds.log", out / "kds.log")
        shutil.copy2(data / "kds.conf", out / "kds.conf")
        shutil.rmtree(data, ignore_errors=True)


def crash(arm, secs):
    """SIGKILL the arm's server - the pid this run started, nothing else - in the middle of a C02 run, mount again, run the checks."""
    a = ARMS[arm]
    oltpc = a["oltpc"]
    out = R / "runs" / f"crash-{arm}"
    if out.exists():
        shutil.rmtree(out)
    data = out / "data"
    data.mkdir(parents=True)
    wal = data / "wal"
    sh("cp", "--reflink=auto", str(BASE / "kds.db"), str(data / "kds.db"))
    sh("cp", "-a", "--reflink=auto", str(BASE / "wal"), str(wal))
    s = Server(a["bin"], oltpc, data, wal, a.get("conf"))
    drv = subprocess.Popen(["taskset", "-c", DRV_CPUS, str(oltpc), "run", "--engine", "kds", "--conn", CONN, "--warehouses", "1", "--terminals", "16",
                            "--rampup", "5", "--measure", str(secs + 60), "--seed", "7", "--templates", a["templates"], *a.get("drv", []),
                            "--out", str(out / "driver.json")], stdout=open(out / "driver.out", "w"), stderr=subprocess.STDOUT)
    time.sleep(secs)
    comm = open(f"/proc/{s.proc.pid}/comm").read().strip()
    s.proc.kill()
    s.proc.wait(timeout=60)
    try:
        drv.wait(timeout=120)
    except subprocess.TimeoutExpired:
        drv.kill()
    time.sleep(3)
    t0 = time.time()
    s = Server(a["bin"], oltpc, data, wal, a.get("conf"))
    try:
        subprocess.run([str(oltpc), "check", "--engine", "kds", "--conn", CONN, "--warehouses", "1", "--out", str(out / "checks.json")],
                       capture_output=True, text=True)
        checks = json.load(open(out / "checks.json"))
        n = sh(str(oltpc), "sql", "--engine", "kds", "--conn", CONN, "--q", "SELECT COUNT(*) FROM oc_order_line", check=False)
        prog(f"crash-{arm}: killed pid comm={comm} after {secs}s, mounted in {time.time() - t0:.0f}s, checks_ok {all(c['ok'] for c in checks)} "
             f"({len(checks)} checks) order_line rows {n.strip()[:40]}")
    finally:
        s.stop()
        shutil.copy2(data / "kds.log", out / "kds.log")
        shutil.rmtree(data, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode")
    ap.add_argument("--arms", default="")
    ap.add_argument("--rep", type=int, default=1)
    ap.add_argument("--rampup", type=int, default=30)
    ap.add_argument("--measure", type=int, default=120)
    ap.add_argument("--idle", type=int, default=60)
    ap.add_argument("--prefix", default="")
    ap.add_argument("--terminals", type=int, default=16)
    a = ap.parse_args()
    if a.mode == "load":
        return load(a.arms)
    if a.mode == "crash":
        for arm in a.arms.split(","):
            crash(arm, a.measure)
        return
    for arm in a.arms.split(","):
        cell(arm, a.rep, a.rampup, a.measure, tag=f"{a.prefix}{arm}-r{a.rep}", terminals=a.terminals, idle=a.idle)
    prog("BATCH DONE")


main()
