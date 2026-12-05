#!/usr/bin/env python3
"""KEY-AA-001-S6, set 4: H4 re-judged on every arm-M rep at ash_interval_ms = 100 (A2 A4 A5-A8 against B2 B4 B5-B8),
by the order's bar: any type's p50 or p99 above the base's spread, or throughput below it. Reads run/ab4.summary.json
(analyze_set4.py); prints markdown tables. usage: judge_set4.py <D>"""
import itertools, json, statistics, sys

D = sys.argv[1]
S = json.load(open(f"{D}/run/ab4.summary.json"))["reps"]
A = [k for k in S if k.startswith("A") and not S[k].get("missing")]
B = [k for k in S if k.startswith("B") and not S[k].get("missing")]
order = list(S)
TYPES = ("new_order", "payment", "order_status", "stock_level", "delivery")


def unit(key, v):
    if key == "NOPM": return f"{v:,.0f} NOPM"
    if key == "tps": return f"{v:,.1f} tps"
    if key == "ratio": return f"{v:.3f}"
    if key in ("commit_wait", "lock_wait", "cpu"): return f"{v:,.1f} µs"
    if key == "dev_write": return f"{v:.3f} ms"
    if key in ("c10", "c20"): return f"{v:.2f} %"
    if key.startswith("delivery"): return f"{v / 1000:.2f} s"
    return f"{v:.2f} ms"


def fig(r, name):
    if name == "NOPM": return r["nopm"]
    if name == "tps": return r["tps"]
    if name == "ratio": return r["delivery"]["ratio"]
    if name == "commit_wait": return r["wait_us_a_txn_by_class"].get("Commit", 0)
    if name == "lock_wait": return r["wait_us_a_txn_by_class"].get("Application", 0)
    if name == "cpu": return r["server_cpu_us_a_txn"]
    if name == "dev_write": return r["device"]["ms_a_write"]
    if name == "c10": return r.get("ash", {}).get("long_wait_share_of_session_samples_pct", {}).get("commit.wal_flush>=10ms")
    if name == "c20": return r.get("ash", {}).get("long_wait_share_of_session_samples_pct", {}).get("commit.wal_flush>=20ms")
    t, p = name.rsplit(" ", 1)
    return r["tx"][t][f"{p}_ms"]


ROWS = [("NOPM", "NOPM", True)] + [("tps", "commits a second, all types", True)] + \
       [(f"{t} {p}", f"{t} {p}", False) for t in TYPES for p in ("p50", "p99")] + [("ratio", "Delivery completed / queued", True)]
DIAG = [("commit_wait", "commit wait a commit (us)"), ("lock_wait", "lock wait a commit (us)"), ("cpu", "server CPU a commit (us)"),
        ("dev_write", "device, ms a write"), ("c10", "ASH: commit.wal_flush >= 10 ms, % of session samples"),
        ("c20", "ASH: commit.wal_flush >= 20 ms, % of session samples")]

print(f"A reps: {A}\nB reps: {B}\nrun order: {order}\n")
print("| rep | " + " | ".join(order) + " |")
print("|---|" + "---|" * len(order))
for key, label, _ in ROWS + [(k, l, None) for k, l in DIAG]:
    vals = []
    for k in order:
        r = S[k]
        v = None if r.get("missing") else fig(r, key)
        vals.append("-" if v is None else f"{v:,.2f}")
    print(f"| {label} | " + " | ".join(vals) + " |")
print()
print("| figure | A, lowest to highest | B, lowest to highest | B's mean against A's | B's reps outside A's spread |")
print("|---|---|---|---|---|")
verdict = []
for key, label, higher_better in ROWS + [(k, l, None) for k, l in DIAG]:
    av = [fig(S[k], key) for k in A]; bv = [fig(S[k], key) for k in B]
    if any(v is None for v in av + bv):
        continue
    lo, hi = min(av), max(av); ma, mb = statistics.mean(av), statistics.mean(bv)
    if higher_better is None:
        out = "-"
    else:
        worse = [k for k in B if (fig(S[k], key) < lo if higher_better else fig(S[k], key) > hi)]
        better = [k for k in B if (fig(S[k], key) > hi if higher_better else fig(S[k], key) < lo)]
        out = f"worse: {', '.join(worse) or 'none'}; better: {', '.join(better) or 'none'}"
        if worse:
            verdict.append((label, worse))
    print(f"| {label} | {unit(key, lo)} to {unit(key, hi)} | {unit(key, min(bv))} to {unit(key, max(bv))} | {100 * (mb - ma) / ma:+.1f} % | {out} |")
print()
print("bars crossed by any B rep:", verdict if verdict else "none")
# per bar, how many B reps lie outside A's spread on the worse side
for label, worse in verdict:
    print(f"  {label}: {len(worse)} of {len(B)} B reps outside A's spread")

# --- The median reading (CLA's proposal under auto gate, run 1796433602210) and its calibrations.
def mw_p_greater(a, b):
    """Exact one-sided Mann-Whitney: P(U_B >= observed) under exchangeability, U_B counting (b > a) pairs, ties 0.5."""
    def u(xs, ys): return sum((y > x) + 0.5 * (y == x) for x in xs for y in ys)
    obs = u(a, b); pool = a + b; n = len(b); hits = tot = 0
    for idx in itertools.combinations(range(len(pool)), n):
        bb = [pool[i] for i in idx]; aa = [pool[i] for i in range(len(pool)) if i not in idx]
        tot += 1; hits += u(aa, bb) >= obs - 1e-9
    return obs, hits / tot
print()
print("| figure | A, lowest to highest | B's median rep | inside A's spread | A's reps outside B's spread on B's worse side | Mann-Whitney U (B worse), one-sided p |")
print("|---|---|---|---|---|---|")
for key, label, higher_better in ROWS:
    av = [fig(S[k], key) for k in A]; bv = [fig(S[k], key) for k in B]
    lo, hi = min(av), max(av); med = statistics.median(bv); blo, bhi = min(bv), max(bv)
    if higher_better:
        inside = med >= lo; a_out = [k for k in A if fig(S[k], key) < blo]
        U, p = mw_p_greater([-x for x in av], [-x for x in bv])
    else:
        inside = med <= hi; a_out = [k for k in A if fig(S[k], key) > bhi]
        U, p = mw_p_greater(av, bv)
    print(f"| {label} | {unit(key, lo)} to {unit(key, hi)} | {unit(key, med)} | {'yes' if inside else 'NO'} | {', '.join(a_out) or 'none'} | U = {U:g} of {len(av) * len(bv)}, p = {p:.3f} |")
