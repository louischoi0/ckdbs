#!/usr/bin/env python3
"""WAL-AE-001-S0's tables from `wal_ae_001_s0.py`'s RUNS.jsonl.

    wal_ae_001_s0_report.py RUNS.jsonl

Bytes: the window's deltas (scenario 5's mix; a width cell's update phase).
E2a's order: the run's end state (`end`), whole run - `ae_wait_us_max`,
`ae_upd_uncopied` and `ae_waits_open` are levels, never deltas.
"""
import json, sys


def pct(a, b):
    return f"{100.0 * a / b:.1f} %" if b else "-"


def bytes_row(name, m):
    log, commits, pairs = m.get("wal_append_lsn", 0), m.get("commits", 0), m.get("ae_pairs", 0)
    e0 = m.get("ae_e0_undo", 0) + m.get("ae_e0_row", 0)
    e1, e2, e1n, e2n = (m.get(k, 0) for k in ("ae_e1", "ae_e2", "ae_e1n", "ae_e2n"))
    per = lambda x: f"{x / pairs:.1f}" if pairs else "-"
    lc = f"{log / commits:,.0f}" if commits else "-"
    return (f"| {name} | {commits:,} | {log:,} | {lc} | {pairs:,} | {m.get('ae_unpaired', 0):,} | "
            f"{pct(e0, log)} | {per(e0)} | {per(e1)} | {per(e2)} | {per(e1n)} | {per(e2n)} | {per(m.get('ae_image', 0))} | "
            f"**{pct(e0 - e1, log)}** | **{pct(e0 - e2, log)}** |")


def order_row(name, e):
    held, broken = e.get("ae_upd_held", 0), e.get("ae_upd_broken", 0)
    same, res = e.get("ae_resolved_same_batch", 0), e.get("ae_waits_resolved", 0)
    cross = broken - same  # a wait still open at the end is across calls too
    mean = f"{e.get('ae_wait_us', 0) / res:,.0f}" if res else "-"
    hist = {b: e.get(f"ae_wait_h{b}", 0) for b in range(24) if e.get(f"ae_wait_h{b}", 0)}
    return (f"| {name} | {e.get('ae_pairs', 0):,} | {e.get('ae_copies', 0):,} | {e.get('ae_data_copies', 0):,} | "
            f"{e.get('ae_data_copies_broken', 0):,} | {held:,} | {broken:,} ({pct(broken, held + broken)}) | "
            f"{same:,} | {cross:,} ({pct(cross, held + broken)}) | {e.get('ae_waits_open', 0):,} | "
            f"{e.get('ae_upd_uncopied', 0):,} | {mean} | {e.get('ae_wait_us_max', 0):,} | {hist} |")


def main():
    runs = [json.loads(l) for l in open(sys.argv[1])]
    print("| cell | commits | log bytes | log a commit | update pairs | unpaired | E0's share of the log | "
          "E0 a pair | E1 a pair | E2 a pair | E1 unaligned | E2 unaligned | before-image a pair | "
          "E1 saves of the log | E2 saves of the log |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for r in runs:
        if "phases" in r:
            for ph, v in r["phases"].items():
                print(bytes_row(f"{r['cell']} {ph}", dict(v["d"]["meta"], commits=v["rows"])))
        elif r.get("d"):
            print(bytes_row(f"{r['cell']} (frames {r['frames']})", r["d"]["meta"]))
    print()
    print("| cell | pairs (run) | page writes | data-page writes owing an update | ... with an undo page behind | "
          "updates held | updates broken | broken, the undo page out in the same call | broken across calls | "
          "waits open at the end | updates never written | mean wait µs (resolved) | max µs | log2 µs histogram |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for r in runs:
        name = r["cell"] + (f" (frames {r['frames']})" if "frames" in r else "")
        print(order_row(name, r.get("end", {})))
    print()
    for r in runs:
        mix = r.get("mix")
        if mix:
            print(f"- {r['cell']}: eqbench rc {r.get('eq_rc')}, mix {mix}, checks {r.get('checks')}, load {r.get('load')}, builders {r.get('builders')}")
        else:
            print(f"- {r['cell']}: " + ", ".join(f"{k} {v['rows']} rows in {v['window_s']:.1f} s ({v['bad']} bad)"
                                                for k, v in r["phases"].items()) + f", load {r.get('load')}")
        d = r.get("d") or r.get("phases", {}).get("update", {}).get("d", {})
        waits = sorted(((v["total_us"], k, v["count"]) for k, v in d.get("waits", {}).items()), reverse=True)[:5]
        print(f"  waits (top 5 by time): {[(k, n, t) for t, k, n in waits]}; ASH: {d.get('ash')}")


if __name__ == "__main__":
    main()
