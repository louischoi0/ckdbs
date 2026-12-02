#!/usr/bin/env python3
"""GA-S0's tables from `ga_s0.py`'s runs.jsonl: GA-R2's figures a cell (the
whole log a row, the commit wait, the row records measured), the log by
record kind, the row records by part (§1's A to G), each candidate's bytes
and time, the declared widths, the spill, PostgreSQL beside them, the waits.

    ga_s0_report.py RUNS.jsonl
"""
import json, re, sys

from fy_s0_report import KIND, hist_q

ROW_KINDS = (5, 6, 29)          # HEAP_INSERT, HEAP_OVERWRITE, BTREE_INSERT
UNDO = {1: "UNDO_WRITE{overwrite}", 2: "UNDO_WRITE{delete-mark}", 3: "UNDO_WRITE{insert}",
        4: "UNDO_WRITE{var-heap append}"}


def units(r):
    """The (label, rows, delta) units of a run: one for scenario 5, one a phase otherwise."""
    if r["cell"].startswith("S5"):
        d = r.get("d") or {}
        rows = d.get("commits") if r["engine"] == "pg" else d.get("meta", {}).get("commits")
        return [(r["cell"], rows or 0, d)]
    return [(f"{r['cell']} {name}", ph["rows"], ph["d"]) for name, ph in r["phases"].items()]


def g(m, k):
    return m.get(k, 0)


def pct(a, b):
    return f"{100 * a / b:.1f} %" if b else "-"


def tallies(m):
    """(name, records, bytes now, V1 bytes, RL bytes, v1 ns, rl ns, not smaller) for each packed tally."""
    out = []
    for prefix, names in (("kind", KIND), ("undo", UNDO)):
        for k, name in sorted(names.items()):
            n = g(m, f"ga_{prefix}{k}_records")
            if n:
                out.append((name, n, g(m, f"ga_{prefix}{k}_bytes"), g(m, f"ga_{prefix}{k}_v1_bytes"),
                            g(m, f"ga_{prefix}{k}_rl_bytes"), g(m, f"ga_{prefix}{k}_v1_ns"),
                            g(m, f"ga_{prefix}{k}_rl_ns"), g(m, f"ga_{prefix}{k}_v1_not_smaller")))
    return out


def row_tallies(m):
    """The tallies GA acts on: the row kinds and every undo append (not the spill's or the index's)."""
    return [t for t in tallies(m) if t[0] in ("HEAP_INSERT", "HEAP_OVERWRITE", "BTREE_INSERT") or
            t[0].startswith("UNDO_WRITE")]


def figures(runs):
    print("## GA-R2's figures a cell\n")
    print("| cell | dur | rows | log bytes | **log a row** | `commit.wal_flush` n | mean | p50 | p95 | p99 "
          "(log2 bound) | rolls; roll-blocked waits (time) | row records and undo appends | their share | "
          "with V1 | **log a row with V1** | with V1 and V2 | **log a row with V1 and V2** |")
    print("|" + "---|" * 17)
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            log = g(m, "wal_append_lsn")
            w = d.get("waits", {}).get("commit.wal_flush", {"count": 0, "total_us": 0})
            h = d.get("flush_hist", {})
            rt = row_tallies(m)
            now, v1 = sum(t[2] for t in rt), sum(t[3] for t in rt)
            # V2 replaces the update's redo record, packed (the smaller of the two is logged).
            ow = next((t for t in rt if t[0] == "HEAP_OVERWRITE"), None)
            v12 = v1
            if ow and g(m, "ga_upd_rows"):
                # HEAP_OVERWRITE's tally holds rollback's and the catalog's too: only the
                # statement's own records (upd_redo_now_bytes) are replaced.
                share = g(m, "ga_upd_redo_now_bytes") / ow[2] if ow[2] else 0
                v12 = v1 - ow[3] * share + g(m, "ga_upd_v2p_bytes")
            us = lambda x: f"{x:,} us" if x is not None else "-"  # noqa: E731
            per = lambda b: f"{b / rows:,.0f} B" if rows else "-"  # noqa: E731
            print(f"| {label} | {r['dur']} | {rows:,} | {log:,} B | **{per(log)}** | {w['count']:,} | "
                  f"{w['total_us'] / w['count'] if w['count'] else 0:,.0f} us | {us(hist_q(h, .5))} | "
                  f"{us(hist_q(h, .95))} | {us(hist_q(h, .99))} | {g(m, 'wal_rolls')} rolls; "
                  f"{g(m, 'contention_wal_roll_blocked_waits')} ({g(m, 'contention_wal_roll_blocked_wait_us'):,} us) | "
                  f"{now:,} B | {pct(now, log)} | {v1:,} B | **{per(log - now + v1)}** ({pct(v1 - now, log)}) | "
                  f"{v12:,.0f} B | **{per(log - now + v12)}** ({pct(v12 - now, log)}) |")
    print()


def by_kind(runs):
    print("## The log by record kind\n")
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            log = g(m, "wal_append_lsn")
            kinds = sorted(((g(m, f"wal_kind{k}_bytes"), g(m, f"wal_kind{k}_records"), k) for k in range(1, 64)),
                           reverse=True)
            cells = [f"{KIND.get(k, k)} {b:,} B ({pct(b, log)}; {n:,} records, {b / n:,.0f} B each)"
                     for b, n, k in kinds if b]
            print(f"- **{label}, {r['dur']}** ({log:,} B, {rows:,} rows): " + "; ".join(cells))
    print()


def parts(runs):
    print("## The row records by part\n")
    print("| cell | dur | statement | records | on the log | A envelope | B padding | C other zero bytes | "
          "D carried, nonzero | G assigned, nonzero |")
    print("|" + "---|" * 10)
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            if g(m, "ga_ins_rows"):
                now, T = g(m, "ga_ins_now_bytes"), g(m, "ga_ins_T")
                print(f"| {label} | {r['dur']} | insert (redo) | {g(m, 'ga_ins_rows'):,} | {now:,} B | "
                      f"{now - T:,} B ({pct(now - T, now)}) | {g(m, 'ga_ins_pad'):,} B ({pct(g(m, 'ga_ins_pad'), now)}) | "
                      f"{g(m, 'ga_ins_zero'):,} B ({pct(g(m, 'ga_ins_zero'), now)}) | 0 B | "
                      f"{g(m, 'ga_ins_nz'):,} B ({pct(g(m, 'ga_ins_nz'), now)}) |")
            if g(m, "ga_upd_rows"):
                T = g(m, "ga_upd_T")
                for half, key, name in (("new", "ga_upd_redo_now_bytes", "update (redo)"),
                                        ("old", "ga_upd_undo_now_bytes", "update (undo, part E)")):
                    now = g(m, key)
                    pad = g(m, f"ga_upd_{half}_pad_asg") + g(m, f"ga_upd_{half}_pad_car")
                    zero = g(m, f"ga_upd_{half}_zero_asg") + g(m, f"ga_upd_{half}_zero_car")
                    car, asg = g(m, f"ga_upd_{half}_nz_car"), g(m, f"ga_upd_{half}_nz_asg")
                    print(f"| {label} | {r['dur']} | {name} | {g(m, 'ga_upd_rows'):,} | {now:,} B | "
                          f"{now - T:,} B ({pct(now - T, now)}) | {pad:,} B ({pct(pad, now)}) | "
                          f"{zero:,} B ({pct(zero, now)}) | {car:,} B ({pct(car, now)}) | "
                          f"{asg:,} B ({pct(asg, now)}) |")
    print()


def parts_of_log(runs):
    """§1's parts as shares of the whole log, a cell."""
    print("## §1's parts, of the whole log\n")
    print("| cell | dur | log | A envelope of the row records and the update's undo append | A the undo appends that carry "
          "no image | B padding | C other zero bytes | D carried, nonzero | G assigned, nonzero | E the before-image's "
          "record, whole | F the spill's pair | row records not a statement's own |")
    print("|" + "---|" * 12)
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            log = g(m, "wal_append_lsn")
            T_i, T_u = g(m, "ga_ins_T"), g(m, "ga_upd_T")
            part_a = (g(m, "ga_ins_now_bytes") - T_i) + (g(m, "ga_upd_redo_now_bytes") - T_u) + \
                     (g(m, "ga_upd_undo_now_bytes") - T_u)
            bare = sum(g(m, f"ga_undo{k}_bytes") for k in (2, 3, 4))
            pad = g(m, "ga_ins_pad") + sum(g(m, f"ga_upd_{h}_pad_{w}") for h in ("new", "old") for w in ("asg", "car"))
            zero = g(m, "ga_ins_zero") + sum(g(m, f"ga_upd_{h}_zero_{w}") for h in ("new", "old") for w in ("asg", "car"))
            car = g(m, "ga_upd_new_nz_car") + g(m, "ga_upd_old_nz_car")
            asg = g(m, "ga_ins_nz") + g(m, "ga_upd_new_nz_asg") + g(m, "ga_upd_old_nz_asg")
            e = g(m, "ga_undo1_bytes")
            f = g(m, "wal_kind16_bytes") + g(m, "ga_undo4_bytes")
            rows_now = sum(g(m, f"ga_kind{k}_bytes") for k in ROW_KINDS)
            other = rows_now - g(m, "ga_ins_now_bytes") - g(m, "ga_upd_redo_now_bytes")
            c = lambda b: f"{b:,} B ({pct(b, log)})"  # noqa: E731
            print(f"| {label} | {r['dur']} | {log:,} B | {c(part_a)} | {c(bare)} | {c(pad)} | {c(zero)} | {c(car)} | "
                  f"{c(asg)} | {c(e)} | {c(f)} | {c(other)} |")
    print()


def candidates(runs):
    print("## The candidates, a record kind\n")
    print("| cell | dur | record | records | now | V1, words | V1, run-length | V1 a record | pack time a record "
          "(words; run-length) | not smaller |")
    print("|" + "---|" * 10)
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            for name, n, now, v1, rl, v1ns, rlns, ns in tallies(m):
                print(f"| {label} | {r['dur']} | {name} | {n:,} | {now:,} B ({now / n:,.0f} B each) | "
                      f"{v1:,} B ({pct(v1 - now, now)}) | {rl:,} B ({pct(rl - now, now)}) | {v1 / n:,.0f} B | "
                      f"{v1ns / n:,.0f} ns; {rlns / n:,.0f} ns | {ns:,} |")
    print("\n## V2, and part D after V1\n")
    print("| cell | dur | updates | cells assigned an update | redo now | V1 | V2 | V2 packed | both images classified "
          "and V2 built, an update "
          "| carried bytes left in the packed redo image | in the packed before-image | part D after V1, of the log "
          "with V1 | stray bytes |")
    print("|" + "---|" * 13)
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            m = d.get("meta", {})
            n = g(m, "ga_upd_rows")
            if not n:
                continue
            log = g(m, "wal_append_lsn")
            rt = row_tallies(m)
            log_v1 = log - sum(t[2] for t in rt) + sum(t[3] for t in rt)
            ow = next((t for t in rt if t[0] == "HEAP_OVERWRITE"), (0, 1, 0, 0))
            d_new = g(m, "ga_upd_new_packed_img") - g(m, "ga_upd_new_packed_img_asg_only")
            d_old = g(m, "ga_upd_old_packed_img") - g(m, "ga_upd_old_packed_img_asg_only")
            now = g(m, "ga_upd_redo_now_bytes")
            print(f"| {label} | {r['dur']} | {n:,} | {g(m, 'ga_upd_cells') / n:.2f} | {now:,} B ({now / n:,.0f} B each) | "
                  f"{ow[3] / ow[1]:,.0f} B each | {g(m, 'ga_upd_v2_bytes') / n:,.0f} B each | "
                  f"{g(m, 'ga_upd_v2p_bytes') / n:,.0f} B each | {g(m, 'ga_upd_v2_ns') / n:,.0f} ns | "
                  f"{d_new:,} B ({d_new / n:,.0f} B each) | {d_old:,} B ({d_old / n:,.0f} B each) | "
                  f"{pct(d_new + d_old, log_v1)} (redo half alone {pct(d_new, log_v1)}) | "
                  f"{g(m, 'ga_upd_stray_bytes'):,} B |")
    print()


def waldump_rows(text):
    out = []
    for line in text.splitlines():
        mt = re.match(r"^(\S+(?:/\S+)?)\s+(\d+) \(\s*[\d.]+\)\s+(\d+) \(\s*[\d.]+\)\s+(\d+) \(\s*[\d.]+\)\s+(\d+) \(", line)
        if mt and int(mt.group(2)):
            out.append((mt.group(1), int(mt.group(2)), int(mt.group(3)), int(mt.group(4)), int(mt.group(5))))
    return sorted(out, key=lambda x: -x[4])


def postgres(runs):
    print("## PostgreSQL 18 on the same cells\n")
    print("Scenario 5 is read a commit record (`TXN_COMMIT`; `Transaction/COMMIT`): each engine's count of "
          "commits also counts transactions that wrote nothing. The other cells are one statement a commit.\n")
    kds = {}
    for r in runs:
        if r["engine"] == "kds" and r["dur"] == "group":
            for label, rows, d in units(r):
                m = d.get("meta", {})
                n = g(m, "wal_kind2_records") if label.startswith("S5") else rows
                rt = row_tallies(m)
                v1 = g(m, "wal_append_lsn") - sum(t[2] for t in rt) + sum(t[3] for t in rt)
                kds[label] = (g(m, "wal_append_lsn") / n if n else 0, v1 / n if n else 0, n)
    print("| cell | commit records | `wal_bytes` | **log a commit record** | records | full-page images | "
          "KDS at `group`: log a commit record; the same with V1 |")
    print("|" + "---|" * 7)
    for r in runs:
        if r["engine"] != "pg":
            continue
        for label, rows, d in units(r):
            n, nbytes, nrec, nfpi = rows, d["wal_bytes"], f"{d['wal_records']:,}", f"{d['wal_fpi']:,}"
            if label.startswith("S5"):
                # The commit count is the LSN window's (pg_waldump); so are the bytes. Under
                # load `pg_stat_wal`'s delta is a timer-flushed count, not that window.
                rs = waldump_rows(d["waldump"]["record"])
                n = next((x[1] for x in rs if x[0] == "Transaction/COMMIT"), rows)
                if rs:
                    nbytes = sum(x[4] for x in rs)
                    nrec = f"{sum(x[1] for x in rs):,} ({d['wal_records']:,})"
                    # Only XLOG/FPI* records are an image each; another type's FPI bytes say not how many.
                    nfpi = f"{sum(x[1] for x in rs if x[0].startswith('XLOG/FPI')):,} ({d['wal_fpi']:,})"
            k = [f"{c}: {v[0]:,.0f} B; {v[1]:,.0f} B ({v[2]:,} commit records)" for c, v in kds.items()
                 if c == label or (label == "S5" and c.startswith("S5"))]
            print(f"| {label} | {n:,} | {nbytes:,} B | **{nbytes / n if n else 0:,.0f} B** | "
                  f"{nrec} | {nfpi} | {'; '.join(k)} |")
    print()
    for r in runs:
        if r["engine"] != "pg":
            continue
        for label, rows, d in units(r):
            for mode in ("rmgr", "record"):
                text = d["waldump"][mode]
                if text.startswith("rc="):
                    print(f"- **{label}, by {mode}**: `pg_waldump` refused the range ({text.splitlines()[0][:160]})")
                    continue
                rs = waldump_rows(text)
                total = sum(x[4] for x in rs)
                cells = [f"{n} {c:,} B ({pct(c, total)}; {cnt:,} records, FPI {f:,} B)" for n, cnt, rec, f, c in rs[:9]]
                print(f"- **{label}, by {mode}** ({total:,} B): " + "; ".join(cells))
    print()


def waits(runs):
    print("## Waits (last run)\n")
    for r in runs:
        if r["engine"] != "kds":
            continue
        for label, rows, d in units(r):
            ash = d.get("ash", {})
            n = sum(ash.values())
            by_event, by_core = {}, {}
            for k, v in ash.items():
                core, state, event, cls = k.split("|")
                by_event[event] = by_event.get(event, 0) + v
                by_core.setdefault(core, {})
                by_core[core][event] = by_core[core].get(event, 0) + v
            top = sorted(by_event.items(), key=lambda x: -x[1])[:5]
            line = ", ".join(f"`{e}` {pct(v, n)}" for e, v in top)
            cores = ""
            if len(by_core) > 1:
                cores = " By core: " + "; ".join(
                    f"core {c} " + ", ".join(f"`{e}` {pct(v, sum(ev.values()))}"
                                             for e, v in sorted(ev.items(), key=lambda x: -x[1])[:3])
                    for c, ev in sorted(by_core.items())) + "."
            ws = sorted(d.get("waits", {}).items(), key=lambda x: -x[1]["total_us"])[:4]
            exact = ", ".join(f"`{e}` {w['count']:,} waits, {w['total_us']:,} us" for e, w in ws)
            print(f"- **{label}, {r['dur']}**: {n} samples at 10 Hz - {line}.{cores} `sys.wait_stats` over the "
                  f"window: {exact}.")
    print()


def main():
    runs = [json.loads(line) for line in open(sys.argv[1])]
    figures(runs)
    by_kind(runs)
    parts(runs)
    parts_of_log(runs)
    candidates(runs)
    postgres(runs)
    waits(runs)
    print("## Host load at each cell's start\n")
    for r in runs:
        print(f"- {r['cell']} {r['arm']} {r['dur']}: loadavg {' '.join(r.get('load', []))}, "
              f"{r.get('builders')} build or test processes")


if __name__ == "__main__":
    main()
