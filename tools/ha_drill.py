#!/usr/bin/env python3
"""ha_drill - HA-AA-001-S4's failover drill, against real kds_server processes.

    ha_drill.py --server BIN --driver OLTPC --work DIR --port P --out F.json
                [--cells busy,quiet,busyw] [--seal 5] [--measure 45] [--seed 1]
                [--probe SYNCBENCH] [--rest 90] [--rested SYNCS_PER_S]
    ha_drill.py --report F.json

One cell: a primary with `archive_dir` and `wal_seal_interval_s`, a standby laid
out from its backup and following, `kill -9` of the primary at a moment the seed
draws, `PROMOTE` at once. On the primary all along:

  C02      (`busy` cells) the perf archive's shape: 1 warehouse, 16 terminals,
           templates `only-dlw`. A `quiet` cell runs without it.
  ledger   2 sessions, each one autocommit INSERT after another, paced.
  history  8 sessions of explicit transactions over 64 lists: reads, appends,
           and appends of what was read, as `ckdbs-sim-mc`'s.
  meta     every 50 ms the log's append point, with the time it was asked at.

Checked, and the drill exits non-zero on the first that fails, on R6 at the end:

  R3, R6   every segment the archive held at the kill is applied; every commit
           answered before the last moment the append point was known to lie
           in those segments is there; and no commit is
           there that was sent after one that is missing was answered (the
           promoted state is a prefix of the log)
  history  `tests/bs/history.hpp` over the history, read on the promoted
           instance; a commit answered past the point above is indeterminate
  R6       every segment is sealed within the interval, or once the archive
           holds what came before it, and its copy begins at the archiver's
           next look; what the kill cut short is judged at the kill
  C02      the driver's own consistency checks
  primary  the killed primary, mounted on its own host, has every commit it
           answered, so what the promoted instance lacks is the archive's; and
           the promoted lists are prefixes of its lists
  controls the same checks refuse the same run with one element, and one
           ledger row, taken out

Reported: the loss (seconds, commits), the promotion's length, the standby's
lag (the age of the oldest log it has not applied), and for every segment the
age its oldest commit had when the archive held it, which is what a kill just
before would have lost.

The two servers share the host. The primary and the promoted server run on CPUs
0-7; the standby follows on 12-15 and is moved at the kill, as its own host's
CPUs would have been free all along. The driver is on 8-11, this process on 16-23.
"""
import argparse, bisect, collections, itertools, json, os, random, shutil, signal, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ha_aa_001_s0 as s0  # noqa: E402
import ha_aa_001_s2 as s2  # noqa: E402
import kwp  # noqa: E402
import sys_meta  # noqa: E402
from ckdbs_cli import ServerConnection  # noqa: E402
from kds_backup import fields  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SEG, KEYS, now = s0.SEG, 64, time.monotonic
LOOK_S = 1.0  # the archiver's look when nothing wakes it (`kIdleWait`)
PROBE_ROW = 1000000001  # the promoted instance's first write
SLACK_S = 0.25  # one tick of core 0 and this process's own two samplings
LOST = (OSError, ConnectionError)


def expect(ok, what, detail=""):
    if not ok:
        raise SystemExit(f"FAIL {what}: {detail}")


def connect(port, timeout=60):
    return kwp.Connection("127.0.0.1", port, timeout=timeout)


def ask(c, sql):
    got, raw, _, _ = c.execute(sql)
    return [{f["name"]: kwp.render_value(f, x) for f, x in zip(got, r)} for r in raw]


def rows(port, sql, timeout=300):
    c = connect(port, timeout)
    out = ask(c, sql)
    c.close()
    return out


def one(port, sql):
    return list(rows(port, sql)[0].values())[0]


class Clients:
    """The ledger's, the history's and the sampler's threads. Every record is
    appended by one thread and read after `join`."""

    def __init__(self, port, sport, seed):
        self.port, self.sport, self.stop = port, sport, threading.Event()
        self.ledger, self.txns, self.meta, self.standby, self.errors = [], [], [], [], []
        self.element = itertools.count(1)
        jobs = [(self.run_ledger, i) for i in range(2)] + [(self.run_history, seed * 100 + i) for i in range(8)]
        jobs += [(self.run_meta, 0), (self.run_standby, 0)]
        self.threads = [threading.Thread(target=self.guard, args=j, daemon=True) for j in jobs]
        for t in self.threads:
            t.start()

    def guard(self, job, arg):
        try:
            job(arg)
        except LOST:
            if not self.stop.is_set():
                self.errors.append(f"{job.__name__}: the connection was lost before the kill")
        except (Exception, SystemExit) as e:  # a refusal that is no part of the run, or `expect`'s
            self.errors.append(f"{job.__name__}: {type(e).__name__}: {e}")

    def join(self):
        for t in self.threads:
            t.join(90)
            expect(not t.is_alive(), "clients", "a thread did not end")
        expect(not self.errors, "clients", self.errors)

    def run_ledger(self, which):
        c, at = connect(self.port), 1 + which
        while not self.stop.is_set():
            row = {"id": at, "sent": now(), "acked": None}
            self.ledger.append(row)
            c.execute(f"INSERT INTO led VALUES ({at}, {which})")
            row["acked"], at = now(), at + 2
            time.sleep(0.005)

    def run_history(self, seed):
        c, r = connect(self.port), random.Random(seed)
        while not self.stop.is_set():
            txn = {"ops": [], "out": "a", "sent": None, "acked": None}
            self.txns.append(txn)
            ops = txn["ops"]
            try:
                c.execute("BEGIN")
                for _ in range(r.randint(1, 4)):
                    k, pick = r.randint(1, KEYS), r.random()
                    if pick < 0.45:
                        e = next(self.element)
                        ops.append(["A", k, e])
                        c.execute(f"UPDATE kv SET val = val || ';{e}' WHERE k = {k}")
                        continue
                    rmw = pick >= 0.85
                    val = ask(c, f"SELECT val FROM kv WHERE k = {k}" + (" FOR UPDATE" if rmw else ""))[0]["val"]
                    ops.append(["R", k, *elements(val)])
                    if rmw:
                        e = next(self.element)
                        ops.append(["A", k, e])
                        c.execute(f"UPDATE kv SET val = '{val};{e}' WHERE k = {k}")
                if r.random() < 0.1:
                    c.execute("ROLLBACK")
                    continue
                txn["out"], txn["sent"] = "i", now()
                c.execute("COMMIT")
                txn["out"], txn["acked"] = "c", now()
            except kwp.KwpError as e:
                if not e.retryable:
                    raise
                c.execute("ROLLBACK")
            time.sleep(0.01)

    def run_meta(self, _):
        c = ServerConnection("127.0.0.1", self.port, timeout=60)
        while not self.stop.is_set():
            asked = now()
            self.meta.append((asked, int(sys_meta.from_text(c.send_command("SHOW META"))["wal_append_lsn"])))
            time.sleep(0.05)

    def run_standby(self, _):
        c = connect(self.sport)
        while not self.stop.is_set():
            r = ask(c, "SHOW STANDBY")[0]
            expect(r["state"] == "following" or self.stop.is_set(), "the standby", r)
            self.standby.append((now(), int(r["next_segment"])))
            time.sleep(0.05)


def elements(val):
    return [int(x) for x in str(val).split(";") if x]


class Archive(threading.Thread):
    """When each segment's copy was begun and when it was whole in the
    archive, at 10 ms."""

    def __init__(self, path):
        super().__init__(daemon=True)
        self.path, self.stop, self.born, self.whole = path, threading.Event(), {}, {}
        self.start()

    def look(self):
        # The archiver copies to `<name>.tmp`, syncs it and renames it.
        for name in os.listdir(self.path):
            stem, copying = (name[:-4], True) if name.endswith(".tmp") else (name, False)
            segment = int(stem.rsplit("-", 1)[1][:-4])
            self.born.setdefault(segment, now())
            if not copying:
                self.whole.setdefault(segment, now())

    def run(self):
        while not self.stop.wait(0.01):
            self.look()


def check_history(binary, txns, lists, certain):
    lines = []
    for t in txns:
        out = "i" if t["out"] == "c" and t["acked"] > certain else t["out"]
        lines.append(f"T {out}")
        lines += [" ".join(map(str, op)) for op in t["ops"]]
    lines += [" ".join(map(str, ["F", k, *v])) for k, v in lists.items()]
    r = subprocess.run([binary], input="\n".join(lines) + "\n", capture_output=True, text=True)
    expect(r.returncode in (0, 1), "history_check", r.stderr)
    return r.returncode == 0, r.stdout


def judge(clients, held, lists, certain):
    """What is there against what was answered: every writing commit as (sent,
    answered, there)."""
    there = {(k, e) for k, v in lists.items() for e in v}
    writes = [(x["sent"], x["acked"], x["id"] in held) for x in clients.ledger]
    for t in clients.txns:
        mine = [(op[1], op[2]) in there for op in t["ops"] if op[0] == "A"]
        if t["sent"] and mine:
            writes.append((t["sent"], t["acked"], all(mine)))
    owed = [w for w in writes if w[1] and w[1] <= certain and not w[2]]
    lost = [w for w in writes if w[1] and not w[2]]
    first_lost = min((w[1] for w in lost), default=None)
    after = [w for w in writes if w[2] and first_lost and w[0] > first_lost]
    return {"answered": sum(1 for w in writes if w[1]), "owed": sum(1 for w in writes if w[1] and w[1] <= certain),
            "owed_missing": len(owed), "lost": len(lost), "first_lost": first_lost, "out_of_order": len(after)}


def state(port):
    lists = {int(r["k"]): elements(r["val"]) for r in rows(port, "SELECT k, val FROM kv")}
    held = {int(r["id"]) for r in rows(port, "SELECT id FROM led")}
    return held, lists, {t: int(one(port, f"SELECT COUNT(*) FROM {t}")) for t in ("oc_orders", "oc_history")}


def backup(port, target):
    c = ServerConnection("127.0.0.1", port, timeout=120)
    for sql, field, want in (("BACKUP START 'drill'", None, None), (f"BACKUP COPY TO '{target}'", "copying", "0"),
                             (f"BACKUP STOP TO '{target}'", "state", "idle")):
        r = c.send_command(sql)
        expect(r.startswith("OK"), sql, r)
        while field and fields(c.send_command("BACKUP STATUS")).get(field) != want:
            time.sleep(0.05)
    c.close()


class Said(threading.Thread):
    """The standby's own lines, kept with the time each was read at."""

    def __init__(self, stream, path):
        super().__init__(daemon=True)
        self.stream, self.path, self.lines = stream, path, []
        self.start()

    def run(self):
        with open(self.path, "a") as f:
            for line in self.stream:
                self.lines.append((now(), line))
                f.write(line)
                f.flush()

    def at(self, text):
        return next((t for t, line in self.lines if text in line), None)


def spread(values):
    v = sorted(values)
    if not v:
        return None
    at = lambda q: round(v[min(len(v) - 1, int(q * len(v)))], 3)
    return {"n": len(v), "p0": at(0), "p25": at(0.25), "p50": at(0.5), "p99": at(0.99), "max": round(v[-1], 3)}


def cell(a, w, name, seed):
    busy, sampled, r = name.startswith("busy"), name.endswith("w"), random.Random(seed)
    root, sport = f"{w}/run", a.port + 1
    shutil.rmtree(root, ignore_errors=True)
    os.makedirs(f"{root}/archive")
    subprocess.run(["cp", "-a", "--reflink=auto", f"{w}/base", f"{root}/src"], check=True)
    os.sync()
    row = {"cell": name, "seed": seed, "seal_s": a.seal, "probes": []}
    for _ in range(3 if a.probe else 0):
        time.sleep(a.rest)
        row["probes"].append(s2.probe(a, w))
        if row["probes"][-1] >= 0.9 * a.rested:
            break
    row["loadavg"] = open("/proc/loadavg").read().strip()
    row["building"] = subprocess.run(["pgrep", "-c", "-f", "cc1plus|cmake --build|ctest"], capture_output=True,
                                     text=True).stdout.strip()
    ash = "ash_interval_ms = 100\n" if sampled else ""
    p, _ = s0.start(a.server, s2.conf(f"{root}/src", a.port, f"{root}/archive", a.seal, ash), a.port)
    backup(a.port, f"{root}/backup")
    sconf = s2.conf(f"{root}/sby", sport, None, 0)
    sb = subprocess.Popen(["taskset", "-c", "12-15", a.server, "--config", sconf, "--standby-from", f"{root}/backup",
                           "--standby-archive", f"{root}/archive"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    said_by = Said(sb.stdout, f"{root}/sby.out")
    while True:
        if sb.poll() is not None:
            said_by.join()
            expect(False, "the standby's start", "".join(line for _, line in said_by.lines)[-2000:])
        try:
            if rows(sport, "SHOW STANDBY")[0]["state"] == "following":
                break
        except LOST:
            pass
        time.sleep(0.05)
    archive, t0 = Archive(f"{root}/archive"), now()
    clients, drv = Clients(a.port, sport, seed), None
    if busy:
        drv = subprocess.Popen(["taskset", "-c", "8-11", a.driver, "run", "--engine", "kds", "--conn",
                                f"127.0.0.1:{a.port}:2", "--warehouses", "1", "--terminals", "16", "--rampup", "5",
                                "--measure", "600", "--seed", str(seed), "--templates", "only-dlw", "--out",
                                f"{root}/driver.json"], stdout=open(f"{root}/driver.out", "w"),
                               stderr=subprocess.STDOUT)
    time.sleep(a.measure + r.uniform(0, a.seal + 2))
    expect(not clients.errors and p.poll() is None and (drv is None or drv.poll() is None), "the load", clients.errors)
    if sampled:
        since = int((t0 + 5) * 1e6)
        seen = s2.fetch(a.port, "SELECT sample_ts_us, state, event, class FROM sys.ash")
        row["ash"] = collections.Counter("/".join(map(str, x[1:])) for x in seen if int(x[0]) >= since).most_common(12)
        row["waits"] = s2.fetch(a.port, "SELECT event, class, count, total_us FROM sys.wait_stats WHERE core IS NULL")

    clients.stop.set()  # what a client meets from here is the kill
    p.kill()
    killed = now()
    p.wait()
    if drv:
        drv.kill()
        drv.wait()
    # Read from the directory and not from the standby's word, which is judged by it.
    archived = 1 + max(int(x.rsplit("-", 1)[1][:-4]) for x in os.listdir(f"{root}/archive") if x.endswith(".log"))
    subprocess.run(["taskset", "-acp", "0-7", str(sb.pid)], check=True, stdout=subprocess.DEVNULL)
    c = connect(sport, 300)
    asked = now()
    said = ask(c, "PROMOTE")[0]
    answered = now()
    c = connect(sport)
    c.execute(f"INSERT INTO led VALUES ({PROBE_ROW}, 9)")
    row["first_write_s"], row["promote_s"] = now() - asked, answered - asked
    turned = said_by.at("standby: promoted at lsn")
    expect(turned is not None, "the standby's own word of its promotion")
    row["applying_s"], row["mounting_s"] = turned - asked, answered - turned
    row["said"], row["recovery"] = said, s0.recovery(f"{root}/sby")
    row["its_words"] = [[round(t - asked, 3), line.strip()] for t, line in said_by.lines if t >= asked]
    row["its_log"] = [x[:200] for x in open(f"{root}/sby/kds.log") if "[recovery]" in x or "] run:" in x]
    clients.join()
    archive.stop.set()
    archive.join()
    expect(said["state"] == "promoted", "PROMOTE", said)

    expect(int(said["next_segment"]) == archived, "promoted short of the archive", f"it holds up to {archived - 1}: {said}")
    certain = max(t for t, lsn in clients.meta if lsn <= archived * SEG)
    held, lists, counts = state(sport)
    row["commits"] = j = judge(clients, held, lists, certain)
    expect(j["owed_missing"] == 0, "a commit answered before the last archived seal is missing", j)
    expect(j["out_of_order"] == 0, "the promoted state is no prefix of the log", j)
    ok, row["history"] = check_history(f"{w}/history_check", clients.txns, lists, certain)
    expect(ok, "history", row["history"])
    # The controls: a run with one thing taken out is refused.
    due = next(x["id"] for x in clients.ledger if x["acked"] and x["acked"] <= certain)
    without = judge(clients, held - {due}, lists, certain)
    expect(without["owed_missing"] == 1 and without["out_of_order"] > 0, "control", f"a missing row passed: {without}")
    sure = next((op[1], op[2]) for t in clients.txns if t["acked"] and t["acked"] <= certain
                for op in t["ops"] if op[0] == "A")
    cut = {k: [e for e in v if (k, e) != sure] for k, v in lists.items()}
    expect(not check_history(f"{w}/history_check", clients.txns, cut, certain)[0], "control", "a missing append passed")
    subprocess.run([a.driver, "check", "--engine", "kds", "--conn", f"127.0.0.1:{sport}:2", "--warehouses", "1",
                    "--out", f"{root}/checks.json"], check=True, stdout=subprocess.DEVNULL)
    row["checks"] = json.load(open(f"{root}/checks.json"))  # the driver exits 0 whatever they say
    expect(row["checks"] and all(x["ok"] for x in row["checks"]), "C02's consistency", row["checks"])
    s2.stop(sb)

    # The lost host, mounted where it stands.
    p, row["primary_mount_s"] = s0.start(a.server, s2.conf(f"{root}/src", a.port, None, 0), a.port)
    row["primary_recovery"] = s0.recovery(f"{root}/src")
    pheld, plists, pcounts = state(a.port)
    s2.stop(p)
    pj = judge(clients, pheld, plists, killed)
    expect(pj["lost"] == 0, "the killed primary lacks a commit it answered", pj)
    more = held - {PROBE_ROW} - pheld or [k for k, v in lists.items() if v != plists[k][:len(v)]]
    expect(not more, "the promoted instance holds what the primary's log does not", more)
    row["c02_lost"] = {t: pcounts[t] - counts[t] for t in counts}

    # What a kill at any instant would have lost, by segment.
    asked_at, lsns = [t for t, _ in clients.meta], [l for _, l in clients.meta]
    age, applied, copied, row["segments"], row["seal_late_s"], row["look_s"] = [], [], [], [], [], []
    begun = min(s for _, s in clients.standby)
    # To the one open at the kill: a seal or a copy that never came is a miss too.
    for segment in range(begun, lsns[-1] // SEG + 1):
        born, whole = archive.born.get(segment), archive.whole.get(segment)
        before = archive.whole.get(segment - 1, killed if segment > begun else 0)
        i = bisect.bisect_right(lsns, segment * SEG)     # the first sample inside it
        n = bisect.bisect_left(lsns, (segment + 1) * SEG)  # the first past it
        first = asked_at[i - 1] if 0 < i < len(lsns) else None  # no commit in it is older
        left = asked_at[n] if n < len(lsns) else None
        row["segments"].append([segment] + [t and round(t - t0, 3) for t in (first, left, born, whole)])
        if whole:
            copied.append(whole - born)
        if whole and first:
            age.append(whole - first)
        seen = next((t for t, s in clients.standby if s > segment), None)
        if whole and seen:
            applied.append(seen - whole)
        # R6 as `backup.md` B11a narrows it: sealed at the interval, or once the
        # archive holds what came before; copied at the archiver's next look.
        if first:
            row["seal_late_s"].append((left or killed) - max(first + a.seal, before))
        if left:
            row["look_s"].append((born or killed) - max(left, before))
    lag = []
    for t, s in clients.standby:
        i = bisect.bisect_right(lsns, s * SEG)
        if i and i < len(lsns) and asked_at[i] <= t:
            lag.append(t - asked_at[i])
    row.update({"loss_s": killed - j["first_lost"] if j["first_lost"] else 0.0, "window_s": killed - t0,
                "log_mb_s": (lsns[-1] - lsns[0]) / 1e6 / (asked_at[-1] - asked_at[0]),
                "copy_s": spread(copied),
                "segment_age_s": spread(age), "apply_s": spread(applied), "lag_s": spread(lag)})
    row["r6_missed"] = []  # a figure of the device's as much as a check: it ends no run
    for what, most in (("seal_late_s", 0), ("look_s", LOOK_S)):
        if max(row[what], default=float("inf")) > most + SLACK_S:  # nothing judged is no pass
            row["r6_missed"].append(what)
        row[what] = spread(row[what])
    del j["first_lost"]
    if not a.keep:
        shutil.rmtree(root)
    return row


def report(path):
    for r in json.load(open(path))["cells"]:
        rec, said = r["recovery"], r["said"]
        print(f"{r['cell']:7s} loss {r['loss_s']:.2f} s, {r['commits']['lost']} of {r['commits']['answered']} own commits, "
              f"C02 {r['c02_lost']}; PROMOTE {r['promote_s']:.2f} s, first write {r['first_write_s']:.2f} s from the asking; "
              f"left: {said['segments_not_applied']}; {r['log_mb_s']:.1f} MB/s of log space, sealed tails counted")
        print(f"        applying {r['applying_s']:.2f} s, mounting {r['mounting_s']:.2f} s")
        print("        promotion's mount, ms:", {k[:-3]: round(v / 1e3) for k, v in rec.items() if k.endswith("_us")},
              {k: rec[k] for k in ("records", "losers", "compensations")}, f"; primary's own {r['primary_mount_s']:.2f} s")
        for k in ("copy_s", "segment_age_s", "apply_s", "lag_s", "seal_late_s", "look_s"):
            print(f"        {k}: {r[k]}")
        print("        history:", r["history"].strip(), "| probes", [round(x) for x in r["probes"]])


def main():
    ap = argparse.ArgumentParser()
    for x in ("server", "driver", "work", "out", "probe", "report"):
        ap.add_argument("--" + x)
    ap.add_argument("--cells", default="busy,quiet,busyw")
    ap.add_argument("--keep", action="store_true", help="leave the last cell's directory")
    for x, d in (("port", 0), ("seal", 5), ("measure", 45), ("seed", 1), ("rest", 90), ("rested", 0)):
        ap.add_argument("--" + x, type=int, default=d)
    a = ap.parse_args()
    if a.report:
        return report(a.report)
    a.server, w = os.path.abspath(a.server), os.path.abspath(a.work)
    shutil.rmtree(w, ignore_errors=True)
    os.makedirs(w)
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O2", "-I", REPO, "-o", f"{w}/history_check",
                    f"{REPO}/tools/history_check.cpp"], check=True)
    os.sched_setaffinity(0, range(16, 24))
    p, _ = s0.start(a.server, s2.conf(f"{w}/base", a.port, None, 0), a.port)
    subprocess.run([a.driver, "load", "--engine", "kds", "--conn", f"127.0.0.1:{a.port}:2", "--warehouses", "1",
                    "--threads", "4", "--seed", "1", "--kinds", s0.KINDS, "--out", f"{w}/load.json"], check=True,
                   stdout=subprocess.DEVNULL)
    c = connect(a.port)
    c.execute("CREATE TABLE led (id int64 PRIMARY KEY, s int64)")
    c.execute("CREATE TABLE kv (k int64 PRIMARY KEY, val varchar)")
    c.execute("INSERT INTO kv VALUES " + ", ".join(f"({k}, '')" for k in range(1, KEYS + 1)))
    s2.stop(p)
    out = {"cells": []}
    if a.probe:
        time.sleep(a.rest)
        a.rested = max(a.rested, s2.probe(a, w))
        out["rested_syncs_per_s"] = a.rested
    try:
        for i, name in enumerate(a.cells.split(",")):
            out["cells"].append(cell(a, w, name, a.seed + i))
            json.dump(out, open(a.out, "w"), indent=1)
            print("PASS", name, "R6 missed: " + ", ".join(missed) if (missed := out["cells"][-1]["r6_missed"]) else "",
                  flush=True)
    finally:
        subprocess.run(["pkill", "-9", "-f", f"{a.server} --config {w}/"])
    report(a.out)
    if any(x["r6_missed"] for x in out["cells"]):
        raise SystemExit("FAIL R6 in a cell above")


if __name__ == "__main__":
    main()
