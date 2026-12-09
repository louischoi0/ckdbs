#!/usr/bin/env python3
"""Read-only: the last run's waits by core (sys.wait_stats delta over the collector's window), ASH counters, and E1's ASH shares.
In the rig directory: python3 -I waits_by_core.py; in the archive: python3 -I waits_by_core.py . collect-waits.json"""
import json, collections, sys
RUNS = sys.argv[1] if len(sys.argv) > 1 else "runs"          # the per-run directories
COLLECT = sys.argv[2] if len(sys.argv) > 2 else "collect.json"  # "collect-waits.json" in the archive

def load(tag):
    return json.load(open(f"{RUNS}/{tag}/{COLLECT}"))

def meta(c, ph, key):
    for r in c[ph]["meta"]:
        if r[1] == key:
            return int(r[2])

def commits(tag):
    d = json.load(open(f"{RUNS}/{tag}/driver.json"))
    return sum(v["commits"] for v in d["tx"].values()), d

EV = ["cpu.on_cpu", "sched.run_queue", "app.lock_wait", "commit.wal_flush", "io.page_read", "sysio.checkpoint"]
for label, tags in (("A/B, last rep (r3)", [f"{c}-{a}-r3" for c in ("C02m", "C04m", "C02x") for a in "AB"]),
                    ("E1, last rep (r2)", [f"E1-C02m-{a}-r2" for a in "ABC"])):
    print(f"#### {label}")
    for tag in tags:
        c = load(tag)
        n, d = commits(tag)
        rec = meta(c, "engine_end", "ash_recorded") - meta(c, "engine_start", "ash_recorded")
        ash = json.load(open(f"{RUNS}/{tag}/ash.json"))
        tot = sum(v for _, v in ash)
        print(f"== {tag}: window {(c['window_ns'][1]-c['window_ns'][0])/1e9:.1f} s, driver commits in window {n}; ash_recorded delta over the window {rec} "
              f"(end total {meta(c,'engine_end','ash_recorded')}, start {meta(c,'engine_start','ash_recorded')}); ash_dropped {meta(c,'engine_end','ash_dropped')}, ash_busy {meta(c,'engine_end','ash_busy')}; "
              f"ash.json (read at the cell's end, whole sampler buffer) {tot} rows")
        print("   ash.json shares: " + "; ".join(f"{e[0]} {v} ({v/tot:.1%})" for e, v in ash))
        # core None is the instance's merged row (the sum of cores 0-7): left out, or every figure is counted twice
        s0 = {(r[0], r[1]): r for r in c["engine_start"]["wait_stats"] if r[0] is not None}
        per = collections.defaultdict(dict)
        allc = collections.defaultdict(lambda: [0, 0, ""])
        for r in c["engine_end"]["wait_stats"]:
            if r[0] is None:
                continue
            b = s0.get((r[0], r[1]))
            dn, dus = r[3] - (b[3] if b else 0), r[4] - (b[4] if b else 0)
            per[r[0]][r[1]] = (dn, dus)
            allc[r[1]][0] += dn; allc[r[1]][1] += dus; allc[r[1]][2] = r[2]
        print("   core | " + " | ".join(f"{e} (s; waits)" for e in EV))
        for core in sorted(per):
            print(f"   {core} | " + " | ".join(f"{per[core].get(e,(0,0))[1]/1e6:.2f} s; {per[core].get(e,(0,0))[0]:,}" for e in EV))
        print("   every event, summed over cores 0-7: waits; total; us a commit (idle.* last)")
        for ev, (cn, us, cl) in sorted(allc.items(), key=lambda x: (x[0].startswith("idle"), -x[1][1])):
            if cn or us:
                print(f"      {ev} [{cl}]: {cn:,} waits; {us/1e6:.2f} s; {us/n:.1f} us a commit")
