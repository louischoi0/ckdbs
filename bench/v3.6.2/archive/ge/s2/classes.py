#!/usr/bin/env python3
"""classes.py <cell-dir> ...: the commit's two spans by the class of sync they were spent in, and
what goes with each class, each cell with its unit.

Three tables over a cell's timed window.

1. `w3_sync_wait` + `w4_sync` a commit, split by the length class of the event (gesumm.py's
   regimes). A span's exact time is split in the proportions of its bucket estimate (each event at
   1.5 times its bucket's lower edge), so a class's µs is an estimate and the row's sum is exact.
2. Of the log syncs of each class, the share begun beside a data-file sync
   (`device_sync_beside_data`: begun while one was in flight or within 16.384 ms after).
3. Second by second (a sync is noted at its end; samples are a second apart):
   - the log syncs of 8.2 to 16.4 ms that ended in a "body second" - a second in which a sync of
     262 ms and over ended, or the one before it - against those in every other second, as a
     count a second and as a share of the log syncs that ended there (a second a long sync
     stalled holds fewer syncs of every length, so the count alone is biased);
   - the seconds in which the data file made 10 syncs or more (the checkpoint's), and the log's
     syncs in them against the other seconds;
   - the roll's own figures from sys.meta: the hold summed over the window, a roll's sync, and how
     the roll found the next segment's body (ready, waited for, or built inline).
"""
import json, os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from gesumm import REGIMES, load, samples, tshare, us  # noqa: E402

CLASSES = (("under 8.2 ms", 0, 12),) + REGIMES[2:]


def split(h, exact):
    total = tshare(h, 0, 63) or 1
    return [exact * tshare(h, lo, hi) / total for _, lo, hi in CLASSES]


def main():
    C = [(d, load(d)) for d in sys.argv[1:]]
    print("### The two spans a commit, by the class of the event they were spent in (estimated split of an exact sum)\n")
    print("| cell | `w3_sync_wait` + `w4_sync` | " + " | ".join("in events of " + c[0] for c in CLASSES) + " |")
    print("|---|---|" + "---|" * len(CLASSES))
    for _, c in C:
        both = c["w3"] + c["w4"]
        parts = [a + b for a, b in zip(split(c["h_w3"], c["w3"]), split(c["h_w4"], c["w4"]))]
        print("| %s | %s | %s |" % (c["tag"], us(both), " | ".join(
            "%s (%.1f %%)" % (us(p), 100.0 * p / both if both else 0.0) for p in parts)))

    print("\n### The same split's bounds: each event at its bucket's lower edge, or at its upper (and never beyond the exact sum less the other classes' lower edges)\n")
    print("| cell | " + " | ".join("in events of " + c[0] for c in CLASSES) + " |")
    print("|---|" + "---|" * len(CLASSES))
    for _, c in C:
        n = max(c["commits"], 1)
        lo, hi = [0.0] * len(CLASSES), [0.0] * len(CLASSES)
        for h, exact in ((c["h_w3"], c["w3"] * n), (c["h_w4"], c["w4"] * n)):
            low = [sum(v * 2.0 ** k for k, v in h.items() if a <= k <= b) for _, a, b in CLASSES]
            for i in range(len(CLASSES)):
                lo[i] += low[i]
                hi[i] += min(2 * low[i], exact - (sum(low) - low[i]))
        both = (c["w3"] + c["w4"]) * n
        # A cell whose two spans are under 100 µs a commit (the floor) has events of 0 µs in the
        # 1 µs bucket: the lower edges pass the exact sum and the bounds say nothing.
        ok = c["w3"] + c["w4"] >= 100
        print("| %s | %s |" % (c["tag"], " | ".join(
            ("%.1f to %.1f %%" % (100.0 * a / both, 100.0 * b / both)) if ok else "-" for a, b in zip(lo, hi))))

    print("\n### Log syncs of each class begun beside a data-file sync\n")
    print("| cell | " + " | ".join(r[0] for r in REGIMES) + " |")
    print("|---|" + "---|" * len(REGIMES))
    for _, c in C:
        cells = []
        for _, lo, hi in REGIMES:
            n = sum(v for k, v in c["h_sync"].items() if lo <= k <= hi)
            b = sum(v for k, v in c["h_beside"].items() if lo <= k <= hi)
            cells.append("%d of %d syncs%s" % (b, n, (" (%.1f %%)" % (100.0 * b / n)) if n else ""))
        print("| %s | %s |" % (c["tag"], " | ".join(cells)))

    print("\n### Second by second: the 8.2 to 16.4 ms syncs beside a body's build, the checkpoint's seconds, the roll\n")
    print("| cell | body seconds | log syncs of 8.2 to 16.4 ms in them | the other seconds | in them | seconds of 10 data-file syncs and over | data-file syncs in one | log syncs in one | log syncs in another second | the rolls' hold, summed | a roll's sync, mean | the next body at the roll: ready, waited for, built inline |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for d, c in C:
        w = json.load(open(d + "/window.json"))
        t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
        S = [json.loads(l) for l in samples(d)]
        S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
        cnt = lambda s, name, lo, hi: sum(x[3] for x in s["hist"] if x[0] is None and x[1] == name and lo <= x[2] <= hi)
        sec = [(cnt(b, "device_sync", 18, 31) - cnt(a, "device_sync", 18, 31), cnt(b, "device_sync", 13, 13) - cnt(a, "device_sync", 13, 13),
                cnt(b, "data_sync", 0, 63) - cnt(a, "data_sync", 0, 63), cnt(b, "device_sync", 0, 63) - cnt(a, "device_sync", 0, 63))
               for a, b in zip(S, S[1:])]
        body = {i for i, x in enumerate(sec) if x[0]} | {i - 1 for i, x in enumerate(sec) if x[0] and i}
        inb = sum(x[1] for i, x in enumerate(sec) if i in body)
        out = sum(x[1] for i, x in enumerate(sec) if i not in body)
        allb = sum(x[3] for i, x in enumerate(sec) if i in body)
        allo = sum(x[3] for i, x in enumerate(sec) if i not in body)
        nb, no = len(body), len(sec) - len(body)
        ck = [x for x in sec if x[2] >= 10]
        rest = [x for x in sec if x[2] < 10]
        rng = lambda v: ("%s to %s" % (format(min(v), ","), format(max(v), ","))) if v else "-"
        mi = lambda s, k: int(s["meta"].get(k, 0) or 0)
        dm = lambda k: mi(S[-1], k) - mi(S[0], k)
        rolls = dm("wal_rolls")
        print("| %s | %d seconds | %s | %d seconds | %s | %d seconds | %s syncs | %s syncs | %s syncs | %s | %s | %d, %d, %d rolls |" % (
            c["tag"], nb, ("%d syncs, %.1f a second, %.2f %% of the log syncs there" % (inb, inb / nb, 100.0 * inb / max(allb, 1))) if nb else "-", no,
            ("%d syncs, %.1f a second, %.2f %% of the log syncs there" % (out, out / no, 100.0 * out / max(allo, 1))) if no else "-", len(ck), rng([x[2] for x in ck]), rng([x[3] for x in ck]),
            rng([x[3] for x in rest]), us(dm("wal_roll_hold_us")), us(dm("wal_roll_sync_us") / rolls) if rolls else "-",
            dm("wal_roll_body_hit"), dm("wal_roll_body_waited"), dm("wal_roll_body_inline")))


if __name__ == "__main__":
    main()
