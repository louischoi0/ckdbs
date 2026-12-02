#!/usr/bin/env python3
"""ab.py <s2-archive> <group>=<A|B|a|x>:<cell-dir>,... ...: GE-S3's judged table, each cell with its unit.

A is GE-S1's binary, B the arm that takes its segment bodies from a pool. A run marked `a` is a
run of GE-S1's binary from another pass that counts in the A/A spread and in nothing else; a run
marked `x` is printed and counts only in the spread "with the runs left out for cause".
For each group (a cell of the grid) it prints a row a run - the two spans, the commit's latency,
the rate, the rolls and the syncs of 262 ms and over in the window, and the bodies taken from the
pool or built in the window (from <cell-dir>.bodies, the arm's own note of each body, placed by
its wall-clock time against the cell's window) - and then the reading by the rule written before
the cells ran (H7, the order's section 5a at GE-S3):

  the fall is 1 - mean(B) / mean(A) of `w3_sync_wait` + `w4_sync` a commit;
  the A/A spread is (max - min) / min over every run of GE-S1's binary in that cell, GE-S2's
  runs (named in S2RUNS, read from <s2-archive>) and this stage's;
  the first clause of the bar (GE-Q2 (a)) is met when the fall is a third or more and larger than
  that spread - at 4 and 8 cores only, where the bar is set; another core count's row carries the
  fall and the spread and no verdict (GE-R8's row).

Beside each run, the block device's own state over the cell's window (<cell-dir>.dev.jsonl,
devsample.py): a device write's and a cache flush's mean time.
"""
import json, os, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, ".."))
from gesumm import load, share, us  # noqa: E402

S2RUNS = {"c4-t32": ("c4-t32-a", "c4-t32-b", "x/c4-t32-c", "dev/c4-t32-d"), "c8-t32": ("c8-t32-a", "c8-t32-b"),
          "c1-t32": ("c1-t32-a", "c1-t32-b")}


def bodies(d):
    """(pooled, built) bodies whose note falls inside the cell's window, and the pool's build in seconds."""
    p = d.rstrip("/") + ".bodies"
    if not os.path.exists(p):
        return None
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    pooled = built = 0
    begin = ready = None
    whole = [0, 0]
    for line in open(p):
        ns, what = line.split()[:2]
        t = int(ns) / 1e9
        if what == "pool-begin":
            begin = t
        elif what == "pool-ready":
            ready = t
        elif what in ("pool", "built"):
            whole[what == "built"] += 1
            if t0 <= t <= t1:
                pooled += what == "pool"
                built += what == "built"
    return pooled, built, (ready - begin) if begin and ready else None, whole


def device(d):
    """A device write's and a cache flush's mean over the cell's window, in µs."""
    p = d.rstrip("/") + ".dev.jsonl"
    if not os.path.exists(p):
        return "not sampled", "not sampled"
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in open(p)]
    S = [s for s in S if t0 <= s["t"] <= t1]
    if len(S) < 2:
        return "under two samples", "under two samples"
    a, b = S[0], S[-1]
    f = lambda t, n: us(1000.0 * (b[t] - a[t]) / max(b[n] - a[n], 1))
    return f("w_ms", "w_ios"), f("f_ms", "f_ios")


def spread(v):
    return (max(v) - min(v)) / min(v)


def pct(x):
    return "%.1f %%" % (100.0 * x)


def main():
    s2 = sys.argv[1]
    groups = []
    for arg in sys.argv[2:]:
        g, runs = arg.split("=")
        groups.append((g, [(r.split(":")[0], r.split(":")[1]) for r in runs.split(",")]))
    print("### A run a row\n")
    L = [(g, arm, d, load(d), bodies(d)) for g, runs in groups for arm, d in runs]
    # The column of a pool built at a cell's start is printed where a cell built one (the first pass).
    pooled_at_start = any(b and b[2] is not None for _, _, _, _, b in L)
    print("| cell | run | arm | `w3_sync_wait` a commit | `w4_sync` a commit | the two together | rate | p50 | p99 | max | rolls in the window | log syncs of 262 ms and over | of 16.4 to 262 ms | of 8.2 to 16.4 ms | the arm's bodies in the window: pooled, built | over the whole cell: pooled, built |%s a device write, mean | a cache flush, mean |" % (" the pool's build before the load |" if pooled_at_start else ""))
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|" + ("---|" if pooled_at_start else ""))
    R = {}
    for g, arm, d, c, b in L:
        R.setdefault(g, []).append((arm, c))
        lat = c["lat"]
        ms = lambda k: "%.2f ms" % (lat[k] / 1e3)
        bw = "%d pooled, %d built" % (b[0], b[1]) if b else "-"
        ball = "%d pooled, %d built" % (b[3][0], b[3][1]) if b else "-"
        pool = ((" %.1f s |" % b[2]) if b and b[2] is not None else " - |") if pooled_at_start else ""
        arm_name = {"A": "A", "B": "B", "a": "A, another pass", "x": "A, another pass, left out for cause"}[arm]
        print("| %s | %s | %s | %s | %s | %s | %s tps | %s | %s | %s | %d rolls | %d syncs | %d syncs | %d syncs | %s | %s |%s %s | %s |" % (
            g, d.rstrip("/"), arm_name, us(c["w3"]), us(c["w4"]), us(c["w3"] + c["w4"]), format(int(round(c["tps"])), ","),
            ms("p50_us"), ms("p99_us"), ms("max_us"), c["rolls"], share(c["h_sync"], 18, 31), share(c["h_sync"], 14, 17),
            share(c["h_sync"], 13, 13), bw, ball, pool, *device(d)))
    print("\n### The reading, by the rule written before the cells ran\n")
    print("| cell | A, mean of the two spans | B, mean | the fall | A/A in this pass | B/B in this pass | A/A over GE-S2's runs | A/A over the runs of GE-S1's binary the rule counts | with the runs left out for cause | a third or more | larger than the spread | GE-Q2 (a)'s first clause |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for g, runs in R.items():
        two = lambda arm: [c["w3"] + c["w4"] for a, c in runs if a == arm]
        A, B = two("A"), two("B")
        if not A or not B:
            continue
        old = []
        for t in S2RUNS.get(g, ()):
            c = load(os.path.join(s2, t))
            old.append(c["w3"] + c["w4"])
        ma, mb = sum(A) / len(A), sum(B) / len(B)
        fall = 1 - mb / ma
        other, out = two("a"), two("x")
        allA = spread(A + old + other)
        withx = "%s (%d runs)" % (pct(spread(A + old + other + out)), len(A + old + other + out)) if out else "none left out"
        aa = pct(spread(A)) if len(A) > 1 else "one run"
        bb = pct(spread(B)) if len(B) > 1 else "one run"
        third, beyond = fall >= 1 / 3, abs(fall) > allA
        print("| %s | %s (%d runs) | %s (%d runs) | %s | %s | %s | %s (%d runs) | %s (%d runs) | %s | %s | %s | %s |" % (
            g, us(ma), len(A), us(mb), len(B), pct(fall), aa, bb, pct(spread(old)) if len(old) > 1 else "-", len(old),
            pct(allA), len(A + old + other), withx, "yes" if third else "no", "yes" if beyond else "no",
            ("met" if third and beyond else "not met") if g.split("-")[0] in ("c4", "c8") else "no bar at this core count (GE-R8's row)"))
    print("\n### Beside the bar, no bar: the rate and the commit's latency, B against A (means of the runs)\n")
    print("| cell | rate, A | rate, B | change | p50, A | p50, B | p99, A | p99, B | change | max, A (each run) | max, B (each run) | `w4_sync`, A | `w4_sync`, B | change | `w3_sync_wait`, A | `w3_sync_wait`, B | change |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for g, runs in R.items():
        if not any(a == "A" for a, _ in runs) or not any(a == "B" for a, _ in runs):
            continue

        def m(arm, f):
            v = [f(c) for a, c in runs if a == arm]
            return sum(v) / len(v)
        ch = lambda f: pct(m("B", f) / m("A", f) - 1)
        ms = lambda v: "%.2f ms" % (v / 1e3)
        tps, p50, p99 = (lambda c: c["tps"]), (lambda c: c["lat"]["p50_us"]), (lambda c: c["lat"]["p99_us"])
        mx = lambda arm: ", ".join("%.0f ms" % (c["lat"]["max_us"] / 1e3) for a, c in runs if a == arm)
        w3, w4 = (lambda c: c["w3"]), (lambda c: c["w4"])
        print("| %s | %s tps | %s tps | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            g, format(int(round(m("A", tps))), ","), format(int(round(m("B", tps))), ","), ch(tps), ms(m("A", p50)),
            ms(m("B", p50)), ms(m("A", p99)), ms(m("B", p99)), ch(p99), mx("A"), mx("B"), us(m("A", w4)), us(m("B", w4)),
            ch(w4), us(m("A", w3)), us(m("B", w3)), ch(w3)))


if __name__ == "__main__":
    main()
