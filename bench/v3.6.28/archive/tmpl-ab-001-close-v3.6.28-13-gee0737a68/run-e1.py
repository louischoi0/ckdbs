#!/usr/bin/env python3
"""TMPL-AB-001 close: interleaved A/B, DEV-TMPFS (WAL on /dev/shm), archive oltpc.
Cells: C02m and C04m in templates mixed (Q5 (a)), C02x with no template registered (H7).
usage: run.py load | run [--reps N --rampup S --measure S]"""
import argparse, json, os, shutil, subprocess, sys, threading, time
from pathlib import Path

R = Path.home() / "bench-runs" / "tmpl-ab-001-close"
ARCH = Path.home() / "workspaces" / "db-perf-archive"
OLTPC = R / "bin" / "oltpc"
BIN = {"A": R / "bin" / "kds_server_A", "B": R / "bin" / "kds_server_B", "C": R / "bin" / "kds_server_C"}
CASES = {"C02m": (1, 16, "mixed"), "C04m": (10, 1, "mixed"), "C02x": (1, 16, "off")}
BASES = {1: "W1", 10: "W10"}
PORT = 15711
SRV_CPUS, DRV_CPUS, COL_CPUS = "0-7", "8-11", "12"
PROG = R / "progress.txt"
SHM = Path("/dev/shm/tmpl-ab-close")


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


cfg = json.load(open(ARCH / "configs" / "KDS-v3.6.22-AA.json"))
KINDS = ",".join(f"{t['name']}={t['kind']}" for t in cfg["logical"]["tables"] if t["kind"] in ("HEAP", "BTREE"))
KINDS = None  # set below from layout mixed
LAYOUT_MIXED = {"oc_warehouse": "BTREE", "oc_district": "BTREE", "oc_customer": "BTREE", "oc_history": "HEAP", "oc_new_order": "BTREE",
                "oc_orders": "BTREE", "oc_order_line": "BTREE", "oc_item": "BTREE", "oc_stock": "BTREE"}
KINDS = ",".join(f"{k}={v}" for k, v in LAYOUT_MIXED.items())
CONN = f"127.0.0.1:{PORT}:2"  # durability group


def conf(data_dir, wal_dir, ash):
    lines = [f"data_file = {data_dir}/kds.db", f"wal_dir = {wal_dir}", f"log_dir = {data_dir}", "log_file = kds.log",
             "listen_address = 127.0.0.1", f"port = {PORT}"]
    lines += [f"{p['name']} = {p['value']}" for p in cfg["parameters"]]
    if ash:
        lines.append("ash_interval_ms = 100")
    return "\n".join(lines) + "\n"


class Server:
    def __init__(self, arm, data_dir, wal_dir, ash=False):
        self.unit = f"tmplabclose-{arm.lower()}"
        self.data_dir = Path(data_dir)
        (self.data_dir / "kds.conf").write_text(conf(self.data_dir, wal_dir, ash))
        sh("systemctl", "--user", "stop", f"{self.unit}.scope", check=False)
        self.proc = subprocess.Popen(["systemd-run", "--user", "--scope", "--collect", "--unit", self.unit, "-p", "MemoryMax=8G",
                                      "taskset", "-c", SRV_CPUS, str(BIN[arm]), "--config", str(self.data_dir / "kds.conf")],
                                     stdout=open(self.data_dir / "stdout.log", "a"), stderr=subprocess.STDOUT)
        for _ in range(180):
            r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", CONN, "--q", "SELECT name FROM sys.wait_event_names"], capture_output=True)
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


def load():
    for w, case in BASES.items():
        base = R / "base" / case
        if base.exists():
            shutil.rmtree(base)
        base.mkdir(parents=True)
        wal = SHM / f"load-{case}"
        shutil.rmtree(wal, ignore_errors=True)
        wal.parent.mkdir(parents=True, exist_ok=True)
        prog(f"load {case} W={w} with arm A")
        s = Server("A", base, wal)
        try:
            sh(str(OLTPC), "load", "--engine", "kds", "--conn", CONN, "--warehouses", str(w), "--threads", "4", "--seed", "1",
               "--kinds", KINDS, "--out", str(base / "load.json"))
            time.sleep(15000 / 1000 + 2)
        finally:
            s.stop()
        shutil.copytree(wal, base / "wal")
        shutil.rmtree(wal)
        prog(f"load {case} done: {sh('du', '-sh', str(base))}")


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


def cell(case, arm, rep, rampup, measure, ash, tag):
    w, terminals, mode = CASES[case]
    base = R / "base" / BASES[w]
    out = R / "runs" / tag
    out.mkdir(parents=True)
    data = out / "data"
    data.mkdir()
    wal = SHM / tag
    shutil.rmtree(wal, ignore_errors=True)
    sh("cp", "--reflink=auto", str(base / "kds.db"), str(data / "kds.db"))
    shutil.copytree(base / "wal", wal)
    host = {"loadavg": os.getloadavg(), "other_kds_server": sh("bash", "-c", "pgrep -c kds_server || true"),
            "cc1plus": sh("bash", "-c", "pgrep -c cc1plus || true")}
    json.dump(host, open(out / "host.json", "w"))
    s = Server(arm, data, wal, ash)
    cpu = None
    try:
        marks = out / "marks"
        marks.mkdir()
        cpu = CpuSampler(s.cgroup())
        cpu.start()
        col = subprocess.Popen(["taskset", "-c", COL_CPUS, str(OLTPC), "collect", "--engine", "kds", "--conn", CONN, "--cgroup", s.cgroup(),
                                "--device", "nvme0n1", "--mark-dir", str(marks), "--timeout", str(rampup + measure + 300), "--out", str(out / "collect.json")])
        prog(f"{tag}: run {rampup}+{measure}s")
        with open(out / "driver.out", "w") as lg:
            d = subprocess.run(["taskset", "-c", DRV_CPUS, str(OLTPC), "run", "--engine", "kds", "--conn", CONN, "--warehouses", str(w), "--terminals", str(terminals),
                                "--rampup", str(rampup), "--measure", str(measure), "--seed", str(1 + rep), "--mark-dir", str(marks),
                                *(["--templates", mode] if mode != "off" else []), "--out", str(out / "driver.json")], stdout=lg, stderr=subprocess.STDOUT)
        if d.returncode != 0:
            raise SystemExit(f"{tag}: driver failed: " + (out / "driver.out").read_text()[-2000:])
        col.wait(timeout=180)
        drv = json.load(open(out / "driver.json"))
        w0, w1 = drv["window"]["start_unix_ns"], drv["window"]["end_unix_ns"]
        drv["server_cpu_us"] = cpu.at(w1) - cpu.at(w0)
        json.dump({"server_cpu_us": drv["server_cpu_us"]}, open(out / "cpu.json", "w"))
        if ash:
            r = sh(str(OLTPC), "sql", "--engine", "kds", "--conn", CONN, "--q",
                   "SELECT event, class, state FROM sys.ash")
            import collections
            cnt = collections.Counter()
            for ln in r.splitlines():
                try:
                    o = json.loads(ln)
                except ValueError:
                    continue
                cnt[json.dumps(o)] += 1
            (out / "ash.json").write_text(json.dumps([[json.loads(k), v] for k, v in cnt.most_common()]))
        sh("taskset", "-c", DRV_CPUS, str(OLTPC), "check", "--engine", "kds", "--conn", CONN, "--warehouses", str(w), "--out", str(out / "checks.json"))
        tot = sum(v["commits"] for v in drv["tx"].values())
        prog(f"{tag}: NOPM {drv['throughput']['nopm']:,.0f} commits {tot} cpu/tx {drv['server_cpu_us'] / max(1, tot):.0f}us aborts {drv['aborts']} failed {drv['failed']}")
    finally:
        if cpu:
            cpu.stop_ev.set()
        s.stop()
        shutil.copy2(data / "kds.log", out / "kds.log") if (data / "kds.log").exists() else None
        shutil.rmtree(data, ignore_errors=True)
        shutil.rmtree(wal, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode")
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--rampup", type=int, default=30)
    ap.add_argument("--measure", type=int, default=60)
    ap.add_argument("--cases", default="C02m,C04m,C02x")
    ap.add_argument("--prefix", default="")
    ap.add_argument("--start", type=int, default=1)
    a = ap.parse_args()
    if a.mode == "load":
        return load()
    for rep in range(a.start, a.reps + 1):
        order = "ABC" if rep % 2 else "CBA"
        for case in a.cases.split(","):
            for arm in order:
                cell(case, arm, rep, a.rampup, a.measure, ash=(rep == a.reps), tag=f"{a.prefix}{case}-{arm}-r{rep}")
    prog("ALL DONE")


main()
