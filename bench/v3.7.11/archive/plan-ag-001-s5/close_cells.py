#!/usr/bin/env python3
"""PLAN-AG-001-S5: the cells of H3 and H4 again, and a sub-chain on cold pages.

  close_cells.py --base BIN --s1 BIN --new BIN --dir D --out F.json --only warm|cold|again
                 [--loads N] [--rounds N] [--block-s S] | --report F.json

`warm`: S1's and S2's cells where the change saves nothing, over S0's `t`, `l`
and `p`, the relations in memory. Four servers a load: `base`, the engine
without the milestone, `base2`, the same binary (the noise floor), `s1`, S1's
engine, which stops a walk and tests no entry (H4 of the `EXISTS`), and `new`.
`cold`: `base` and `new` over a pool of 512 frames where `t` alone has 2,000
pages; `pool` leaves the file in the page cache, `device` drops it from there
before each statement. `again`: three cells of `warm` over more loads, without `s1`.

All servers sit on CPU 2 and the client on CPU 4; those not being read are
stopped. A round reads one block an arm and the arms rotate. Every reply of a
cell is compared between the arms. A load's figure is the p50 and p99 of its
blocks together; its `blocks` are the p50s, for the hypotheses' own wording.
"""
import argparse
import json
import os
import random
import signal
import statistics
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../../../v3.7.10/archive/plan-ag-001-s0"))
import index_step_probe as probe  # noqa: E402

L, E, G = probe.L, probe.E, probe.G
HALF = E.format("p.id <= {} AND ", "t.acct = p.id AND {}")
WARM = [
    ("CREATE INDEX x ON t (st)", [("H3", "LIMIT 10 of 40,107, no row passes", G + "st = 1 AND ts = 0 LIMIT 10")]),
    ("CREATE INDEX x ON l (w)", [
        ("H3", "LIMIT 1, 1 entry", L.format(1, "", 1)),
        ("H3", "LIMIT 1, 30 entries, none passes", "SELECT id, v FROM l WHERE w = 30 AND v = -1 LIMIT 1")]),
    ("CREATE INDEX x ON t (u)", [
        ("H3", "EXISTS 2000 x 1", E.format("", "t.u = p.id")),
        ("H3", "EXISTS 2000 x 1, none passes", E.format("", "t.u = p.id AND t.st = 9")),
        ("H4", "one entry, no conjunct on the key", G + "u = 77")]),
    ("CREATE INDEX x ON t (acct, kd)", [
        ("H3", "EXISTS 99 x 2000, half a key, none passes", HALF.format(99, "t.st = 9"))]),
    ("CREATE INDEX x ON t (acct, kd, grp)", [
        ("H4", "a conjunct keeps all", G + "acct = 7 AND grp > 0"),
        ("H4", "three conjuncts keep all", G + "acct = 7 AND grp > 0 AND grp <= 2000 AND kd != 99"),
        ("H4", "no conjunct on the key", G + "acct = 7"),
        ("H4", "no conjunct on the key, no row passes", G + "acct = 7 AND st = 9"),
        ("H4", "an UPDATE, a conjunct keeps all, no row passes", "UPDATE t SET ts = 0 WHERE acct = 7 AND grp > 0 AND st = 9")]),
    ("CREATE INDEX x ON t (acct, kd) COVERING (grp)", [
        ("H4", "covered: a conjunct keeps all", G + "acct = 7 AND grp > 0")]),
    ("CREATE INDEX x ON t (u, st)", [("H4", "one entry, a conjunct keeps it", G + "u = 77 AND st >= 0")]),
    ("CREATE INDEX x ON t (grp, kd, st)", [
        ("H4", "EXISTS 2000 x 100, a conjunct keeps all", E.format("", "t.grp = p.id AND t.st >= 0"))]),
]
COLD = [
    ("CREATE INDEX x ON t (acct, kd)", [
        ("H3", "EXISTS 9 x 2000, half a key, none passes", HALF.format(9, "t.st = 9")),
        ("H3", "EXISTS 9 x 2000, half a key, a tenth pass", HALF.format(9, "t.grp <= 200"))]),
    ("CREATE INDEX x ON t (st)", [
        ("H3", "LIMIT 10 of 40,107, no row passes", G + "st = 1 AND ts = 0 LIMIT 10"),
        ("H3", "LIMIT 10 of 40,107", G + "st = 1 LIMIT 10")]),
]


def quantile(us, q):
    us = sorted(us)
    return us[min(len(us) - 1, int(q * len(us)))]


def small_pool(p, c, directory, server, port):
    """The loaded volume mounted again under 512 frames, which the load's statements would not fit."""
    os.kill(p.pid, signal.SIGCONT)
    c.close()
    p.terminate()
    p.wait(60)
    conf = os.path.join(directory, "kds.conf")
    text = open(conf).read().replace("buffer_pool_frames = 65536", "buffer_pool_frames = 512")
    open(conf, "w").write(text)
    log = open(os.path.join(directory, "server.out"), "a")
    p = probe.subprocess.Popen(["taskset", "-c", "2", server, os.path.join(directory, "p.db"), "--config", conf,
                                "--log-dir", directory], stdout=log, stderr=log)
    for _ in range(200):
        try:
            return p, probe.kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if p.poll() is not None:
                sys.exit("the server stopped; see " + log.name)
            time.sleep(0.1)
    sys.exit("the server did not mount again")


def drop(path):
    fd = os.open(path, os.O_RDONLY)
    os.fdatasync(fd)
    os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
    os.close(fd)


def run(o, arms, groups, modes, out):
    os.makedirs(o.dir)
    for n in range(o.loads):
        out["loadavg"].append(open("/proc/loadavg").read().strip())
        up = {}
        try:
            for i, arm in enumerate(arms):
                where, server = os.path.join(o.dir, f"{n}-{arm}"), getattr(o, arm.rstrip("2") if arm == "base2" else arm)
                up[arm] = probe.start(server, where, o.port + i)
                probe.load(up[arm][1], 200000)
                if modes != ("warm",):  # one group a run: its index is built before the pool shrinks
                    up[arm][1].execute(groups[0][0])
                    up[arm] = small_pool(*up[arm], where, server, o.port + i)
                os.kill(up[arm][0].pid, signal.SIGSTOP)
            for ddl, cells in groups:
                for arm in arms if modes == ("warm",) else ():
                    os.kill(up[arm][0].pid, signal.SIGCONT)
                    up[arm][1].execute(ddl)
                    os.kill(up[arm][0].pid, signal.SIGSTOP)
                for hypothesis, label, sql in cells:
                    for mode in modes:
                        us, blocks, replies = {a: [] for a in arms}, {a: [] for a in arms}, {}
                        for r in range(o.rounds):
                            turn = (r + n) % len(arms)
                            for arm in arms[turn:] + arms[:turn]:
                                p, c = up[arm]
                                db = os.path.join(o.dir, f"{n}-{arm}", "p.db")
                                os.kill(p.pid, signal.SIGCONT)
                                for _ in range(1 if mode == "device" else 3):
                                    replies.setdefault(arm, probe.text_of(c.execute(sql)))
                                block, end = [], time.perf_counter() + o.block_s
                                while time.perf_counter() < end or len(block) < 3:
                                    if mode == "device":
                                        drop(db)
                                    began = time.perf_counter()
                                    c.execute(sql)
                                    block.append((time.perf_counter() - began) * 1e6)
                                os.kill(p.pid, signal.SIGSTOP)
                                us[arm] += block
                                blocks[arm].append(quantile(block, 0.5))
                        if len({tuple(x) for x in replies.values()}) != 1:
                            sys.exit(f"{label}: the replies differ")
                        for arm in arms:
                            out["rows"].append({"load": n, "mode": mode, "h": hypothesis, "cell": label, "arm": arm, "n": len(us[arm]),
                                                **{f"p{int(q * 100)}": quantile(us[arm], q) for q in (0, 0.25, 0.5, 0.95, 0.99)},
                                                "blocks": blocks[arm]})
                        if n == 0:
                            os.kill(up["new"][0].pid, signal.SIGCONT)
                            print(mode, label, probe.steps(up["new"][1], sql)[-1:], flush=True)
                            os.kill(up["new"][0].pid, signal.SIGSTOP)
                for arm in arms if modes == ("warm",) else ():
                    os.kill(up[arm][0].pid, signal.SIGCONT)
                    up[arm][1].execute("DROP INDEX x")
                    os.kill(up[arm][0].pid, signal.SIGSTOP)
            json.dump(out, open(o.out, "w"))
        finally:
            for p, _ in up.values():
                os.kill(p.pid, signal.SIGCONT)
                p.terminate()
                p.wait(60)


def worse(new, old, n=20000):
    """One-sided: how often a permutation of the loads' logs is as bad for `new`."""
    rng, both, at = random.Random(1), new + old, len(new)
    seen, hits = statistics.mean(new) - statistics.mean(old), 0
    for _ in range(n):
        rng.shuffle(both)
        hits += statistics.mean(both[:at]) - statistics.mean(both[at:]) >= seen - 1e-12
    return hits / n


def report(path):
    rows = json.load(open(path))["rows"]
    for mode, h, cell in dict.fromkeys((r["mode"], r["h"], r["cell"]) for r in rows):
        by = {}
        for r in rows:
            if (r["mode"], r["cell"]) == (mode, cell):
                by.setdefault(r["arm"], []).append(r)
        print(f"\n{mode} | {h} | {cell}")
        for arm, mine in by.items():
            print(f"  {arm:6}" + "".join(f" {q} {statistics.median(r[q] for r in mine):10,.1f}"
                                         for q in ("p0", "p25", "p50", "p95", "p99")) + f"  n {sum(r['n'] for r in mine)}")
        pair = {q: [statistics.mean([by[a][i][q] for a in ("base", "base2") if a in by]) for i in range(len(by["base"]))]
                for q in ("p50", "p99")}
        for arm in [a for a in by if a != "base"]:
            line = f"  {arm:6}"
            for q in ("p50", "p99"):
                under = [r[q] for r in by["base"]] if arm == "base2" else pair[q]
                ratio = [r[q] / u for r, u in zip(by[arm], under)]
                line += f" | {q} {statistics.median(ratio):.3f} ({min(ratio):.3f}-{max(ratio):.3f})"
            old = [r["p50"] for a in ("base", "base2") if a in by and a != arm for r in by[a]]
            full = sum(all(x >= 1.05 * y for x, y in zip(r["blocks"], b["blocks"])) for r, b in zip(by[arm], by["base"]))
            print(line + f" | p worse {worse([r['p50'] for r in by[arm]], old):.4f} | loads with every block 5 % worse {full}")
        if "s1" in by:
            ratio = [r["p50"] / s["p50"] for r, s in zip(by["new"], by["s1"])]
            print(f"  new over s1 | p50 {statistics.median(ratio):.3f} ({min(ratio):.3f}-{max(ratio):.3f})")


def main():
    a = argparse.ArgumentParser()
    for x in ("base", "s1", "new", "dir", "out", "only", "report"):
        a.add_argument("--" + x)
    a.add_argument("--loads", type=int, default=8)
    a.add_argument("--rounds", type=int, default=4)
    a.add_argument("--block-s", type=float, default=0.15)
    a.add_argument("--port", type=int, default=15990)
    o = a.parse_args()
    if o.report:
        return report(o.report)
    os.sched_setaffinity(0, {4})
    out, top = {"loadavg": [], "rows": []}, o.dir
    if o.only == "warm":
        run(o, ("base", "base2", "s1", "new"), WARM, ("warm",), out)
    elif o.only == "again":
        names = ("no conjunct on the key, no row passes", "EXISTS 99 x 2000, half a key, none passes", "a conjunct keeps all")
        some = [(ddl, [c for c in cells if c[1] in names]) for ddl, cells in WARM]
        run(o, ("base", "base2", "new"), [g for g in some if g[1]], ("warm",), out)
    else:
        for i, group in enumerate(COLD):
            o.dir = f"{top}-{i}"
            run(o, ("base", "new"), [group], ("pool", "device"), out)


if __name__ == "__main__":
    main()
