#!/usr/bin/env python3
"""BTREE-AA-001-S0's tables from `btree_aa_001_s0.py`'s runs.

    btree_aa_001_s0_report.py RUNS.jsonl

Every figure is the mix window's delta (`d`), summed as the driver reads it:
split counters process-wide, the log's bytes the stream's. Markdown out.
"""
import json, sys

SHAPES = ["append", "division", "compaction", "index", "heap_growth"]
ROLES = ["new_leaf", "old_leaf", "parent_insert", "marked_root", "new_internal", "divided",
         "new_root", "anchor", "other"]


def main():
    runs = [json.loads(l) for l in open(sys.argv[1])]
    print("## Split bytes by shape, against the whole log\n")
    print("| cell | commits | whole log B | split recs | split B | split B / commit | "
          + " | ".join(f"{s} recs / B (% of split B)" for s in SHAPES) + " |")
    print("|---|" + "---|" * (5 + len(SHAPES)))
    for r in runs:
        d = r["d"]["meta"] if r.get("d") else {}
        log = d.get("wal_append_lsn", 0)
        commits = d.get("commits", 0) or r.get("rows", 0)
        tot = sum(d.get(f"baa_{s}_bytes", 0) for s in SHAPES)
        recs = sum(d.get(f"baa_{s}_recs", 0) for s in SHAPES)
        cells = []
        for s in SHAPES:
            b = d.get(f"baa_{s}_bytes", 0)
            cells.append(f"{d.get(f'baa_{s}_recs', 0):,} / {b:,} ({100 * b / tot if tot else 0:.1f} %)")
        print(f"| {r['cell']} | {commits:,} | {log:,} | {recs:,} | {tot:,} | "
              f"{tot / commits if commits else 0:,.0f} | " + " | ".join(cells) + " |")

    print("\n## B1 against B0, append splits (H2) and the whole log (Q2)\n")
    print("| cell | appends | B0 B | B1 B (R6 applied) | B1 / B0 | B1 not shorter | link-only appends | "
          "saving / whole log | saving B / commit |")
    print("|---|---|---|---|---|---|---|---|---|")
    for r in runs:
        d = r["d"]["meta"] if r.get("d") else {}
        b0, b1 = d.get("baa_append_bytes", 0), d.get("baa_b1_bytes", 0)
        log = d.get("wal_append_lsn", 0)
        commits = d.get("commits", 0) or r.get("rows", 0)
        print(f"| {r['cell']} | {d.get('baa_append_recs', 0):,} | {b0:,} | {b1:,} | "
              f"{b1 / b0 if b0 else 0:.3f} | {d.get('baa_b1_not_shorter', 0)} | {d.get('baa_b1_link_only', 0):,} | "
              f"{100 * (b0 - b1) / log if log else 0:.2f} % | {(b0 - b1) / commits if commits else 0:,.0f} |")

    print("\n## Page roles: pages and mean packed bytes, by shape\n")
    print("| cell | shape | " + " | ".join(ROLES) + " | internal right-splits | internal divides | root growths |")
    print("|---|---|" + "---|" * (len(ROLES) + 3))
    for r in runs:
        d = r["d"]["meta"] if r.get("d") else {}
        for s in SHAPES:
            if not d.get(f"baa_{s}_recs"):
                continue
            cells = []
            for ro in ROLES:
                n, b = d.get(f"baa_{s}_{ro}_pages", 0), d.get(f"baa_{s}_{ro}_packed", 0)
                cells.append(f"{n:,} x {b / n:,.0f}" if n else "-")
            print(f"| {r['cell']} | {s} | " + " | ".join(cells) + f" | {d.get(f'baa_{s}_rsplits', 0)} | "
                  f"{d.get(f'baa_{s}_divides', 0)} | {d.get(f'baa_{s}_roots', 0)} |")

    print("\n## Held pages that also paid a write-fetch image in the same checkpoint interval\n")
    print("| cell | shape | held pages imaged twice | their fetch images, B | of the whole log | "
          "of which nothing stamped between (pure) | pure B | pure of the whole log | checkpoints begun |")
    print("|---|---|---|---|---|---|---|---|---|")
    for r in runs:
        d = r["d"]["meta"] if r.get("d") else {}
        log = d.get("wal_append_lsn", 0)
        for s in SHAPES:
            n = d.get(f"baa_{s}_fetchdup", 0)
            if not d.get(f"baa_{s}_recs"):
                continue
            b = d.get(f"baa_{s}_fetchdup_bytes", 0)
            pn, pb = d.get(f"baa_{s}_fetchpure", 0), d.get(f"baa_{s}_fetchpure_bytes", 0)
            print(f"| {r['cell']} | {s} | {n:,} | {b:,} | {100 * b / log if log else 0:.2f} % | {pn:,} | {pb:,} | "
                  f"{100 * pb / log if log else 0:.2f} % | {d.get('baa_ckpt_begins', 0)} |")

    print("\n## By relation (scenario 5 cells; the process's whole run, load included)\n")
    print("| cell | relation | shape | records | bytes | B1 bytes for its appends |")
    print("|---|---|---|---|---|---|")
    for r in runs:
        if "rel" not in r:
            continue
        names = {str(t.get("oid")): t.get("name") for t in r["rel"]["tables"]}
        e = r["end"]
        oids = sorted({k.split("_")[1] for k in e if k.startswith("baao_")})
        for oid in oids:
            for s in SHAPES:
                n = e.get(f"baao_{oid}_{s}_recs", 0)
                if not n:
                    continue
                b1 = e.get(f"baao_{oid}_b1_bytes", "") if s == "append" else ""
                print(f"| {r['cell']} | {names.get(oid, 'oid ' + oid)} | {s} | {n:,} | "
                      f"{e.get(f'baao_{oid}_{s}_bytes', 0):,} | {b1 if b1 == '' else f'{b1:,}'} |")

    print("\n## Throughput and checks\n")
    print("| cell | rows or ops | window s | eqbench checks | load avg at start |")
    print("|---|---|---|---|---|")
    for r in runs:
        m = r.get("mix", {})
        print(f"| {r['cell']} | {m.get('ops', r.get('rows', ''))} | {m.get('wall_s', r.get('window_s', '')):.1f} | "
              f"{r.get('checks', '-')} | {r.get('load', '-')} |"
              if isinstance(m.get('wall_s', r.get('window_s')), (int, float)) else
              f"| {r['cell']} | {m.get('ops', r.get('rows', ''))} | - | {r.get('checks', '-')} | {r.get('load', '-')} |")

    print("\n## Waits in the window (ASH-backed wait_stats; the run is its cell's last)\n")
    for r in runs:
        w = r["d"]["waits"] if r.get("d") else {}
        top = sorted(w.items(), key=lambda kv: -kv[1]["total_us"])[:6]
        print(f"- {r['cell']}: " + "; ".join(f"`{k}` {v['count']:,} / {v['total_us'] / 1e3:,.1f} ms" for k, v in top)
              + f"; ASH samples {len(r['d']['ash']) if r.get('d') else 0}")


if __name__ == "__main__":
    main()
