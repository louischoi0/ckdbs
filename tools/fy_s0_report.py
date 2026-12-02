#!/usr/bin/env python3
"""FY-S0's tables from `fy_s0.py`'s runs.jsonl: FY-R9's three figures a cell
and arm (the whole log a row, the commit wait, the split's own bytes), the
pages by role, scenario 5's log by record kind, and the waits.

    fy_s0_report.py RUNS.jsonl
"""
import json, sys
from collections import defaultdict

KIND = {1: "TXN_BEGIN", 2: "TXN_COMMIT", 3: "TXN_ABORT", 4: "PAGE_INIT", 5: "HEAP_INSERT", 6: "HEAP_OVERWRITE",
        7: "HEAP_DELETE_MARK", 8: "SLOT_RETIRE", 10: "FULL_PAGE_IMAGE", 11: "CHECKPOINT_BEGIN",
        12: "CHECKPOINT_END", 13: "PAD", 14: "UNDO_WRITE", 16: "VARHEAP_APPEND", 17: "INDEX_INSERT",
        18: "ASSERT_RESERVE", 23: "HEAP_DELETE_UNMARK", 26: "ANCHOR_UPDATE", 28: "VARHEAP_RELEASE",
        29: "BTREE_INSERT", 30: "BTREE_SPLIT", 35: "PACKED_PAGE_IMAGE", 36: "SLOT_FREE",
        37: "PACKED_BTREE_SPLIT"}


def hist_q(h, q):
    """The log2 bucket's upper bound (us) holding quantile q of commit.wal_flush."""
    items = sorted((int(k), v) for k, v in h.items())
    n = sum(v for _, v in items)
    if not n:
        return None
    acc = 0
    for k, v in items:
        acc += v
        if acc >= q * n:
            return 2 ** (k + 1)  # bucket 0 is everything under 2 us
    return None


def rows_of(r):
    if r["cell"].startswith("S5"):
        return (r["d"] or {}).get("meta", {}).get("commits")
    return r.get("rows")


def main():
    runs = [json.loads(l) for l in open(sys.argv[1])]
    print("| cell | dur | arm | rows | log bytes | log a row | split records | split bytes | split a record | "
          "split share | `commit.wal_flush` n | mean us | p50 | p95 | p99 (us, log2 bound) | rolls; roll-blocked waits (us) |")
    print("|" + "---|" * 16)
    for r in runs:
        d = r.get("d") or {}
        m = d.get("meta", {})
        rows = rows_of(r) or 0
        log = m.get("wal_append_lsn", 0)
        sr = m.get("wal_split_records", 0) + m.get("wal_packed_split_records", 0)
        sb = m.get("wal_split_bytes", 0) + m.get("wal_packed_split_bytes", 0)
        w = d.get("waits", {}).get("commit.wal_flush", {"count": 0, "total_us": 0})
        h = d.get("flush_hist", {})
        # A delta of 0 is dropped by the driver: absent is 0.
        rb = m.get("one_contention_wal_roll_blocked_waits", 0)
        rbu = m.get("one_contention_wal_roll_blocked_wait_us", 0)
        rolls = m.get("one_wal_rolls", 0)
        print(f"| {r['cell']} | {r['dur']} | {r['arm']} | {rows:,} | {log:,} | {log / rows if rows else 0:,.0f} | "
              f"{sr:,} | {sb:,} | {sb / sr if sr else 0:,.0f} | {100 * sb / log if log else 0:.1f} % | "
              f"{w['count']:,} | {w['total_us'] / w['count'] if w['count'] else 0:,.0f} | {hist_q(h, .5)} | "
              f"{hist_q(h, .95)} | {hist_q(h, .99)} | {rolls} rolls; {rb} ({rbu:,}) |")
    print()
    print("Client-side latency a statement (ms) and scenario 5's mix:")
    for r in runs:
        print(f"- {r['cell']} {r['dur']} {r['arm']}: client {r.get('client_ms')} mix {r.get('mix')}")
    print()
    print("Pages by role (the `pack` arm's `strict` runs):")
    print("| cell | role | pages | mean packed bytes | not packed | mean pack ns |")
    print("|---|---|---|---|---|---|")
    for r in runs:
        for role, v in sorted((r.get("roles") or {}).items()):
            print(f"| {r['cell']} | {role} | {v['pages']:,} | {v['packed_bytes'] / v['pages']:,.0f} | "
                  f"{v['verbatim']} | {v['ns'] / v['pages']:,.0f} |")
    print()
    print("Log by record kind (bytes, share), every cell's `group` arms:")
    for r in runs:
        if r["dur"] != "group" or not r.get("d"):
            continue
        m = r["d"]["meta"]
        kinds = {int(k[len("wal_kind"):-len("_bytes")]): v for k, v in m.items()
                 if k.startswith("wal_kind") and k.endswith("_bytes") and v}
        tot = sum(kinds.values())
        parts = ", ".join(f"{KIND.get(k, k)} {v:,} ({100 * v / tot:.1f} %)"
                          for k, v in sorted(kinds.items(), key=lambda x: -x[1]))
        print(f"- {r['cell']} {r['arm']}: total {tot:,}: {parts}")
    print()
    print("Waits (ASH, 10 Hz; every run is its cell's only run at its arm and durability):")
    for r in runs:
        ash = (r.get("d") or {}).get("ash") or []
        c = defaultdict(int)
        for a in ash:
            c[(a.get("class"), a.get("event"))] += 1
        top = sorted(c.items(), key=lambda x: -x[1])[:5]
        n = sum(c.values())
        print(f"- {r['cell']} {r['dur']} {r['arm']}: {n} samples; " +
              ", ".join(f"{e} ({k}) {v}" for (k, e), v in top))


if __name__ == "__main__":
    main()
