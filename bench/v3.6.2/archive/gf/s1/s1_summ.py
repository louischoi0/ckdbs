#!/usr/bin/env python3
"""s1_summ.py <run-dir>: GF-S1's tables from its cells, each cell with its unit, and the readings
of H1 to H3 by the rules of plan.md (written before the cells ran).

The cells are GE's (bench/v3.6.2/archive/ge/cell.sh); every span, sync and roll figure is
gesumm.py's - the delta between the first and the last 1 Hz sample inside the cell's window -
and the rate, the latency and the wait events are eqbench's own over its mix. `cells.txt` in the
run directory names each cell that ran: "<tag> <arm> <cores> <durability>", in the order run.
Run from the archive: python3 -I s1_summ.py .   (gesumm.py is found at ../../ge/).
"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
for p in (os.path.join(HERE, "..", "..", "ge"), os.environ.get("GE_ARCHIVE", "")):
    if p and os.path.exists(os.path.join(p, "gesumm.py")):
        sys.path.insert(0, p)
        break
from gesumm import load, samples, share, us  # noqa: E402

ARM = {"A": "A", "arm": "arm", "aw": "A-w", "armw": "arm-w", "p": "P"}


def window(d):
    w = json.load(open(d + "/window.json"))
    return w["window_start_unix"], w["window_start_unix"] + w["window_s"]


def series(d, key):
    t0, t1 = window(d)
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    return [int(float(s["meta"][key])) for s in S]  # a missing key is an error, not a 0 (see removed())


def removed(d):
    """`wal_segments_removed` over the window: `sys.meta` prints it on core 0 only, so the samples
    taken while the sampler's session sat elsewhere carry no value and are left out; a step
    between two samples that are not neighbours is the reclaims of the gap together."""
    t0, t1 = window(d)
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    v = [int(s["meta"]["wal_segments_removed"]) for s in S if s["meta"].get("wal_segments_removed") is not None]
    return v, (len(v), len(S))


def delta(d, key):
    v = series(d, key)
    return v[-1] - v[0]


def bodies(d):
    """Bodies noted by the spike binary (not by A): pooled and built inside the window, and the
    built bodies' build times in ms (the "built" note to the "done" note)."""
    p = d.rstrip("/") + ".bodies"
    if not os.path.exists(p):
        return None
    t0, t1 = window(d)
    pooled = built = 0
    begun, times = {}, []
    for line in open(p):
        f = line.split()
        t, what, name = int(f[0]) / 1e9, f[1], f[2]
        if what == "pool" and t0 <= t <= t1:
            pooled += 1
        elif what == "built":
            begun[name] = t
            built += t0 <= t <= t1
        elif what == "done" and name in begun and t0 <= begun[name] <= t1:
            times.append(1000.0 * (t - begun[name]))
    return pooled, built, times


def device(d):
    p = d.rstrip("/") + ".dev.jsonl"
    if not os.path.exists(p):
        return "not sampled", "not sampled"
    t0, t1 = window(d)
    S = [json.loads(l) for l in open(p)]
    S = [s for s in S if t0 <= s["t"] <= t1]
    if len(S) < 2:
        return "under two samples", "under two samples"
    a, b = S[0], S[-1]
    f = lambda t, n: us(1000.0 * (b[t] - a[t]) / max(b[n] - a[n], 1))
    return f("w_ms", "w_ios"), f("f_ms", "f_ios")


def pct(x):
    return "%+.1f %%" % (100.0 * x)


def spread(v):
    return (max(v) - min(v)) / min(v) if min(v) else 0.0


def main():
    run = sys.argv[1].rstrip("/")
    cells = [l.split() for l in open(run + "/cells.txt")]
    C = {}
    order = []
    for tag, arm, cores, dur in cells:
        d = run + "/" + tag
        if not os.path.exists(d + "/out.json"):
            print("cell %s (%s): no out.json - %s\n" % (tag, arm, open(d + "/FAIL").read().strip() if os.path.exists(d + "/FAIL") else "unknown"))
            continue
        c = load(d)
        c.update(arm=arm, cores=int(cores), dur=dur, d=d, group=tag.rsplit("-", 1)[0], two=c["w3"] + c["w4"],
                 alive=open(d + "/stopcheck").read().strip().split("=")[1] if os.path.exists(d + "/stopcheck") else "?")
        C[tag] = c
        order.append(tag)
    groups = []
    for t in order:
        if C[t]["group"] not in groups:
            groups.append(C[t]["group"])
    ms = lambda c, k: "%.2f ms" % (c["lat"][k] / 1e3)

    print("### A cell a row, in the order run\n")
    print("| cell | arm | cores, durability | rate | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | `app.lock_wait` an operation | `sched.run_queue` an operation | `commit.wal_flush` an operation | failed | checks | server alive at return |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for t in order:
        c = C[t]
        print("| %s | %s | %d cores, `%s` | %s tps | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %d failed | %s | %s |" % (
            t, ARM[c["arm"]], c["cores"], c["dur"], format(int(round(c["tps"])), ","), us(c["w3"]), us(c["w4"]), us(c["two"]),
            ms(c, "p0_us"), ms(c, "p25_us"), ms(c, "p50_us"), ms(c, "p95_us"), ms(c, "p99_us"), ms(c, "max_us"), us(c["cpu"]),
            us(c["events"].get("app.lock_wait", 0)), us(c["events"].get("sched.run_queue", 0)),
            us(c["events"].get("commit.wal_flush", 0)), c["failed"], c["checks"], c["alive"]))

    print("\n### The log's syncs, the rolls and the bodies, over each cell's window\n")
    print("| cell | arm | parked commits | log syncs | a log sync, mean | inline on the reactor (`contention_syncs_inline`) | the writer's (`contention_syncs_writer`) | of 8.2 to 16.4 ms | of 16.4 to 262 ms | of 262 ms and over | rolls | segments removed (`wal_segments_removed`), each reclaim's count | bodies noted in the window: pooled, built | a built body's build, each | a device write, mean | a cache flush, mean | flushes waited out a commit (`contention_wal_flush_wait_out_us`) |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for t in order:
        c = C[t]
        d = c["d"]
        n, tt = c["device_sync"]
        rem, seen = removed(d)
        steps = [b - a for a, b in zip(rem, rem[1:]) if b - a]
        if not rem:
            remtxt = "not read (the field is core 0's; the sampler's session sat on another core)"
        else:
            remtxt = "%d removed%s%s" % (sum(steps), (": steps of " + ", ".join(str(x) for x in steps)) if steps else "",
                                         "" if seen[0] == seen[1] else " (read in %d of %d samples, on core 0 only)" % seen)
        b = bodies(d)
        if c["arm"] == "A":
            bw, bt = "not noted (A)", "-"
        elif b is None:
            bw, bt = "no note", "-"
        else:
            bw = "%d pooled, %d built" % (b[0], b[1])
            bt = ", ".join("%.0f ms" % x for x in b[2]) if b[2] else "-"
        print("| %s | %s | %s/s | %s syncs | %s | %s syncs | %s syncs | %d syncs | %d syncs | %d syncs | %d rolls | %s | %s | %s | %s | %s | %s |" % (
            t, ARM[c["arm"]], format(int(round(c["commits"] / c["secs"])), ","), format(n, ","), us(tt / max(n, 1)),
            format(delta(d, "contention_syncs_inline"), ","), format(delta(d, "contention_syncs_writer"), ","),
            share(c["h_sync"], 13, 13), share(c["h_sync"], 14, 17), share(c["h_sync"], 18, 31), c["rolls"],
            remtxt, bw, bt, *device(d),
            us(delta(d, "contention_wal_flush_wait_out_us") / max(c["commits"], 1))))

    def by(g, arm):
        return [C[t] for t in order if C[t]["group"] == g and C[t]["arm"] == arm]

    print("\n### The A/A spread a group ((max - min) / min over the group's A runs of this pass)\n")
    print("| group | A runs | rate | the two spans | p99 | server CPU an operation |")
    print("|---|---|---|---|---|---|")
    SP = {}
    for g in groups:
        A = by(g, "A")
        if len(A) < 2:
            print("| %s | %d runs | no spread | no spread | no spread | no spread |" % (g, len(A)))
            continue
        SP[g] = {"rate": spread([c["tps"] for c in A]), "two": spread([c["two"] for c in A]),
                 "p99": spread([c["lat"]["p99_us"] for c in A]), "cpu": spread([c["cpu"] for c in A])}
        s = SP[g]
        print("| %s | %d runs | %.1f %% | %.1f %% | %.1f %% | %.1f %% |" % (g, len(A), 100 * s["rate"], 100 * s["two"], 100 * s["p99"], 100 * s["cpu"]))

    print("\n### Each arm against the group's A runs (the mean of A; the change is arm / mean A - 1)\n")
    print("| group | arm | rate | change | the two spans | change | p50 | p99 | change | max | server CPU an operation | change | `app.lock_wait` | `sched.run_queue` |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for g in groups:
        A = by(g, "A")
        if not A:
            continue
        mean = lambda f: sum(f(c) for c in A) / len(A)
        mr, mt, mp, mc = mean(lambda c: c["tps"]), mean(lambda c: c["two"]), mean(lambda c: c["lat"]["p99_us"]), mean(lambda c: c["cpu"])
        print("| %s | A, mean of %d | %s tps | - | %s | - | %.2f ms | %.2f ms | - | %s | %s | - | %s | %s |" % (
            g, len(A), format(int(round(mr)), ","), us(mt), mean(lambda c: c["lat"]["p50_us"]) / 1e3, mp / 1e3,
            " and ".join("%.0f ms" % (c["lat"]["max_us"] / 1e3) for c in A), us(mc),
            us(mean(lambda c: c["events"].get("app.lock_wait", 0))), us(mean(lambda c: c["events"].get("sched.run_queue", 0)))))
        for t in order:
            c = C[t]
            if c["group"] != g or c["arm"] == "A":
                continue
            print("| %s | %s | %s tps | %s | %s | %s | %.2f ms | %.2f ms | %s | %.0f ms | %s | %s | %s | %s |" % (
                g, ARM[c["arm"]], format(int(round(c["tps"])), ","), pct(c["tps"] / mr - 1), us(c["two"]),
                pct(c["two"] / mt - 1) if mt else "-", c["lat"]["p50_us"] / 1e3, c["lat"]["p99_us"] / 1e3, pct(c["lat"]["p99_us"] / mp - 1),
                c["lat"]["max_us"] / 1e3, us(c["cpu"]), pct(c["cpu"] / mc - 1), us(c["events"].get("app.lock_wait", 0)),
                us(c["events"].get("sched.run_queue", 0))))

    print("\n### The readings, by plan.md's rules\n")
    # H1
    g = "c1"
    A, arm, armw, aw = by(g, "A"), by(g, "arm"), by(g, "armw"), by(g, "aw")
    if len(A) >= 2 and arm and armw:
        lo, s = min(c["tps"] for c in A), SP[g]["rate"]
        floor = lo * (1 - s)
        fell = arm[0]["tps"] < floor
        wfell = armw[0]["tps"] < floor
        n = lambda v: format(int(round(v)), ",")
        inl = lambda c: delta(c["d"], "contention_syncs_inline")
        void = [c for c in armw + aw if inl(c) != 0]
        print("- **H1, the figures**: A's lowest run %s tps, A/A spread %.1f %%, so the line is %s tps. The arm %s tps (%s the line; %s against A's lowest; %s of its %s log syncs inline), the arm-w %s tps (%s the line; %s against A's lowest; %s inline)%s." % (
            n(lo), 100 * s, n(floor), n(arm[0]["tps"]), "under" if fell else "not under", pct(arm[0]["tps"] / lo - 1),
            n(inl(arm[0])), n(arm[0]["device_sync"][0]), n(armw[0]["tps"]), "under" if wfell else "not under", pct(armw[0]["tps"] / lo - 1), n(inl(armw[0])),
            (", the A-w %s tps (%s against A's lowest; %s inline)" % (n(aw[0]["tps"]), pct(aw[0]["tps"] / lo - 1), n(inl(aw[0])))) if aw else ""))
        # plan.md: a -w cell with an inline count that is not 0 is void; "refuted" and "standing" both need the arm-w.
        if void:
            byplan = "not determined - the -w cell%s void by the plan's test (inline syncs not 0: %s)%s" % (
                "s are" if len(void) > 1 else " is", ", ".join("%s %d" % (c["tag"], inl(c)) for c in void),
                "" if fell else ", and the arm's own fall is not beyond the spread")
        elif not fell:
            byplan = "not determined - the arm's fall does not appear beyond the spread"
        else:
            byplan = "refuted" if wfell else "standing"
        print("- **H1 by plan.md's rules: %s.** By the order's section 3 alone (the arm-w under A's lowest run by more than the spread): %s." % (
            byplan, "refuted" if wfell else "not refuted"))
    else:
        print("- **H1**: not determined - the group's cells are not all there (%d A, %d arm, %d arm-w)." % (len(A), len(arm), len(armw)))
    # H2
    h2 = []
    for g, name in (("c4s", "`strict`"), ("c4r", "`relaxed`")):
        A, arm = by(g, "A"), by(g, "arm")
        if len(A) < 2 or not arm:
            h2.append(None)
            print("- **H2, %s**: not determined - cut (%d A runs, %d arm runs)." % (name, len(A), len(arm)))
            continue
        moved = []
        parts = []
        for key, f, unit in (("rate", lambda c: c["tps"], "tps"), ("p99", lambda c: c["lat"]["p99_us"] / 1e3, "ms")):
            v = [f(c) for c in A]
            s = SP[g][key]
            lo, hi = min(v) * (1 - s), max(v) * (1 + s)
            x = f(arm[0])
            out = x < lo or x > hi
            moved.append(out)
            parts.append("%s: A %s and %s %s, spread %.1f %%, band %s to %s, the arm %s %s - %s" % (
                key, format(round(v[0], 2), ","), format(round(v[1], 2), ","), unit, 100 * s, format(round(lo, 2), ","), format(round(hi, 2), ","),
                format(round(x, 2), ","), unit, "outside" if out else "inside"))
        h2.append(any(moved))
        print("- **H2, %s**: %s. %s." % (name, "; ".join(parts), "Moved" if any(moved) else "Not moved"))
    if any(x is True for x in h2):
        print("- **H2 refuted.**")
    elif all(x is False for x in h2):
        print("- **H2 standing.**")
    else:
        print("- **H2 not determined** as a whole (a cell cut); what ran is above.")
    # H3
    h3 = []
    for g in ("c4", "c8"):
        A, arm, p = by(g, "A"), by(g, "arm"), by(g, "p")
        if len(A) < 2 or not arm or not p:
            h3.append(None)
            print("- **H3, %s**: not determined - cut (%d A runs, %d arm, %d P)." % (g, len(A), len(arm), len(p)))
            continue
        m = sum(c["two"] for c in A) / len(A)
        fa, fp, s = 1 - arm[0]["two"] / m, 1 - p[0]["two"] / m, SP[g]["two"]
        if abs(fa) <= s:
            h3.append(None)
            verdict = "not determined (the arm's fall is inside the A/A spread)"
        else:
            h3.append(fp >= fa / 2)
            verdict = "P's fall is half the arm's or more" if fp >= fa / 2 else "P's fall is under half the arm's"
        print("- **H3, %s**: A's mean %s (runs %s; spread %.1f %%), the arm %s (fall %.1f %%), P %s (fall %.1f %%; %s). A third or more beyond the spread: the arm %s, P %s." % (
            g, us(m), " and ".join(us(c["two"]) for c in A), 100 * s, us(arm[0]["two"]), 100 * fa, us(p[0]["two"]), 100 * fp, verdict,
            "yes" if fa >= 1 / 3 and fa > s else "no", "yes" if fp >= 1 / 3 and fp > s else "no"))
    if all(x is True for x in h3):
        print("- **H3 refuted.**")
    elif all(x is False for x in h3):
        print("- **H3 standing.**")
    else:
        print("- **H3 not determined** as a whole; each core count is above.")


if __name__ == "__main__":
    main()
