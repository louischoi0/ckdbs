#!/usr/bin/env python3
"""covar.py <cells.json>: the 4-core cells' server CPU an operation against their flush wait-out.

**Written after the cells were read**, so it is no part of H9 and rules nothing: H9's three clauses
were written before any cell ran and pairs2.py reads them. What this adds is the reading the cells
themselves ask for - 12 of the 16 cells at 4 cores waited flushes out for 47 to 376 us a commit
(`WalStream::WaitOutFlushInFlight`, a `yield` loop), where the first A/B's 4-core cells but one read 0.7
to 1.7.

One model, least squares over the 4-core cells: cpu = c + k * wait_out + d * arm, where cpu is
server CPU an operation (us), wait_out is `contention_wal_flush_wait_out_us` over the window's
parked commits (us a commit), and arm is 0 for A (5168f2ee3) and 1 for B' (a20f3c1cc). d is B' less
A at one wait-out; its 95 % interval is Student's t on the residual degrees of freedom.
"""
import json
import math
import sys

T975 = {5: 2.571, 6: 2.447, 7: 2.365, 8: 2.306, 9: 2.262, 10: 2.228, 11: 2.201, 12: 2.179, 13: 2.160}

rows = []
for c in json.load(open(sys.argv[1])):
    if not c["tag"].startswith("c4-") or not c.get("commits"):
        continue
    wo = c["meta"].get("contention_wal_flush_wait_out_us", 0) / c["commits"]
    dw = c["device_write"]
    rows.append((c["tag"], 1.0 if "-b" in c["tag"] else 0.0, wo, c["cpu"], c["tps"], dw[1] / dw[0] if dw[0] else 0))


def ols(X, y):
    n, p = len(X), len(X[0])
    M = [[sum(X[i][a] * X[i][b] for i in range(n)) for b in range(p)] + [1.0 if a == b else 0.0 for b in range(p)]
         for a in range(p)]
    for a in range(p):  # Gauss-Jordan: the normal matrix's inverse beside it
        M[a] = [v / M[a][a] for v in M[a]]
        for b in range(p):
            if b != a:
                M[b] = [vb - M[b][a] * va for vb, va in zip(M[b], M[a])]
    inv = [r[p:] for r in M]
    xty = [sum(X[i][a] * y[i] for i in range(n)) for a in range(p)]
    beta = [sum(inv[a][b] * xty[b] for b in range(p)) for a in range(p)]
    res = [y[i] - sum(beta[a] * X[i][a] for a in range(p)) for i in range(n)]
    s2 = sum(r * r for r in res) / (n - p)
    return beta, [math.sqrt(s2 * inv[a][a]) for a in range(p)], res, s2


y = [r[3] for r in rows]
(c0, k, d), (se_c, se_k, se_d), res, s2 = ols([[1.0, r[2], r[1]] for r in rows], y)
df = len(rows) - 3
mean_y = sum(y) / len(y)
r2 = 1 - sum(r * r for r in res) / sum((v - mean_y) ** 2 for v in y)

print("| cell | binary | flush wait-out a commit | server CPU an operation | the model's residual | rate | a device write, mean |")
print("|---|---|---|---|---|---|---|")
for r, e in zip(rows, res):
    print(f"| {r[0]} | {'B-prime' if r[1] else 'A'} | {r[2]:.1f} µs | {r[3]:.1f} µs | {e:+.1f} µs | {r[4]:,.0f} tps | {r[5]:.0f} µs |")
print()
t = T975[df]
print(f"- **The model over the {len(rows)} cells at 4 cores** (written after they were read; it rules nothing): server CPU an "
      f"operation = {c0:.1f} µs + {k:.2f} x the flush wait-out a commit, {d:+.1f} µs for B'. Standard errors {se_c:.1f} µs, "
      f"{se_k:.2f} and {se_d:.1f} µs; the residuals' standard deviation is {math.sqrt(s2):.1f} µs on {df} degrees of freedom; "
      f"the model holds {r2 * 100:.1f} % of the cells' variance.")
print(f"- **B' less A at one wait-out**: {d:+.1f} µs, 95 % interval {d - t * se_d:+.1f} to {d + t * se_d:+.1f} µs "
      f"({(d - t * se_d) / c0 * 100:+.1f} to {(d + t * se_d) / c0 * 100:+.1f} % of the model's CPU at no wait-out).")
print(f"- **What a wait-out costs**: {k:.2f} µs of server CPU an operation for each µs a commit's flushes were waited out "
      f"(95 % interval {k - t * se_k:.2f} to {k + t * se_k:.2f}).")
clean = [r for r in rows if r[2] <= 5.0]
print(f"- **The {len(clean)} cells with a wait-out of 5 µs a commit or under**: "
      + "; ".join(f"{r[0]} {r[3]:.1f} µs at {r[4]:,.0f} tps" for r in clean) + ".")


def arm_term(sub):  # d and its 95 % interval over a subset of the cells
    (_, _, dd), (_, _, se), _, _ = ols([[1.0, r[2], r[1]] for r in sub], [r[3] for r in sub])
    tt = T975[len(sub) - 3]
    return dd, dd - tt * se, dd + tt * se


# How far the arm term rests on a few cells (added on the review's finding; as post hoc as the model).
top = max(rows, key=lambda r: r[2])
spun = [r for r in rows if r[2] > 5.0]
cuts = ((f"without {top[0]}, the cell with the largest wait-out", [r for r in rows if r is not top]),
        (f"over the {len(spun)} cells with a wait-out above 5 µs a commit only", spun),
        ("with both cuts", [r for r in spun if r is not top]))
FIRST = 11.3  # µs: B less A over the first A/B's three clean pairs (its pairs.py)
terms = [(label, arm_term(sub)) for label, sub in cuts]
print("- **The same term on fewer cells**: " + "; ".join(
    f"{label} {dd:+.1f} µs ({lo:+.1f} to {hi:+.1f}; the first A/B's +{FIRST} µs is {'inside' if lo <= FIRST <= hi else 'outside'})"
    for label, (dd, lo, hi) in terms) + ".")
loo = [arm_term([r for r in rows if r is not x])[0] for x in rows]
print(f"- **Leaving out one cell at a time**, the term runs from {min(loo):+.1f} to {max(loo):+.1f} µs.")
(_, _, _, g), (_, _, _, se_g), _, _ = ols([[1.0, r[2], r[1], r[1] * r[2]] for r in rows], y)
tg = T975[len(rows) - 4]
print(f"- **A slope of its own for B'** (the model with an arm x wait-out term): {g:+.3f} µs a µs, 95 % interval "
      f"{g - tg * se_g:+.3f} to {g + tg * se_g:+.3f}; no difference of slope is visible.")
wa = [r[2] for r in rows if not r[1]]
wb = [r[2] for r in rows if r[1]]
print(f"- **The wait-out by binary** (it is measured after the binary is chosen, so a binary could move it): mean "
      f"{sum(wa) / len(wa):.1f} µs a commit in A's {len(wa)} cells, {sum(wb) / len(wb):.1f} in B''s {len(wb)}.")
