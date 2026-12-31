#!/usr/bin/env python3
"""Applies rule.md to slices.jsonl and prints the results file's tables.
    python3 -I read.py"""
import collections
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
rows = [json.loads(line) for line in open(os.path.join(HERE, "slices.jsonl"))]
at = {(r["cell"], r["shape"], r["mode"], r["round"]): r for r in rows}
rounds = (1, 2, 3)
bad = [(r["round"], r["cell"], r["shape"], r["mode"], r["errors"], r["wrong"], r["first_error"])
       for r in rows if r["errors"] or r["wrong"]]
print("void slices:", bad or "none")
print("slices:", len(rows), " unsent (slices with any, total):",
      sum(1 for r in rows if r["unsent"]), sum(r["unsent"] for r in rows))
shapes = list(dict.fromkeys(r["shape"] for r in sorted(rows, key=lambda r: (r["shape"]))))


def us(x):
    return f"{x / 1000:.2f} ms" if x >= 1000 else f"{x:.0f} us"


def three(cell, shape, mode, f):
    return " / ".join(f(at[(cell, shape, mode, n)]) for n in rounds)


def ratio(shape, mode, f, a="cold", b="warm"):
    return [f(at[(a, shape, mode, n)]) / f(at[(b, shape, mode, n)]) for n in rounds]


p50 = lambda r: r["stmt"]["p50_us"]
p99 = lambda r: r["stmt"]["p99_us"]
hot = lambda r: r["hot"]["p99_us"]
for mode in ("closed", "open"):
    print(f"\n## {mode}: the statement\n")
    print("| shape | figure | pool | warm | cold | ask | cold/warm by round | cold/ask by round |")
    print("|---|---|---|---|---|---|---|---|")
    for s in shapes:
        if ("cold", s, mode, 1) not in at:
            continue
        for name, f in (("p50", p50), ("p99", p99)):
            print(f"| {s} | {name} | " + " | ".join(
                three(c, s, mode, lambda r: us(f(r))) for c in ("pool", "warm", "cold", "ask")) + " | " +
                " ".join(f"{x:.2f}" for x in ratio(s, mode, f)) + " | " +
                " ".join(f"{x:.2f}" for x in ratio(s, mode, f, "cold", "ask")) + " |")
        if mode == "closed":
            print(f"| {s} | a second | " + " | ".join(
                three(c, s, mode, lambda r: f"{r['per_s']:,.0f}/s") for c in ("pool", "warm", "cold", "ask")) +
                " | " + " ".join(f"{x:.2f}" for x in ratio(s, mode, lambda r: r["per_s"])) + " | " +
                " ".join(f"{x:.2f}" for x in ratio(s, mode, lambda r: r["per_s"], "cold", "ask")) + " |")

print("\n## open: the never-miss sessions\n")
print("| shape | figure | pool | warm | cold | ask | cold/warm by round | cold above every pool round |")
print("|---|---|---|---|---|---|---|---|")
for s in shapes:
    if ("cold", s, "open", 1) in at:
        for name, f in (("p50", lambda r: r["hot"]["p50_us"]), ("p99", hot)):
            top = max(f(at[("pool", s, "open", n)]) for n in rounds)
            ok = all(f(at[("cold", s, "open", n)]) > top for n in rounds)
            print(f"| {s} | {name} | " + " | ".join(
                three(c, s, "open", lambda r: us(f(r))) for c in ("pool", "warm", "cold", "ask")) + " | " +
                " ".join(f"{x:.2f}" for x in ratio(s, "open", f)) + f" | {'yes' if ok else 'no'} |")

print("\n## the reads\n")
print("| shape | slice | read share, cold | read share, warm | reads a statement, cold | us a read, cold "
      "| us a read, ask | parks a statement, cold | Q1: p50, hot p99 | statements |")
print("|---|---|---|---|---|---|---|---|---|---|")
for s in shapes:
    mode = "closed" if ("cold", s, "closed", 1) in at else "open"
    q50 = min(ratio(s, mode, p50)) >= 1.3
    qh = ("cold", s, "open", 1) in at and min(ratio(s, "open", hot)) >= 1.3
    qh = "-" if ("cold", s, "open", 1) not in at else ("pass" if qh else "fail")
    print(f"| {s} | {mode} | " + " | ".join((
        three("cold", s, mode, lambda r: f"{100 * r['read_share']:.0f} %"),
        three("warm", s, mode, lambda r: f"{100 * r['read_share']:.0f} %"),
        three("cold", s, mode, lambda r: f"{r['reads'] / r['statements']:.1f}"),
        three("cold", s, mode, lambda r: f"{r['read_us'] / max(1, r['reads']):.0f} us"),
        three("ask", s, mode, lambda r: f"{r['read_us'] / max(1, r['reads']):.0f} us"),
        three("cold", s, mode, lambda r: f"{r['parks'] / r['statements']:.1f}"),
        f"{'pass' if q50 else 'fail'}, {qh}",
        three("cold", s, mode, lambda r: str(r["statements"])))) + " |")

print("\n## waits, round 3 (ms of the slice; ASH samples at 10 Hz)\n")
print("| cell | shape | slice | io.page_read | sched.run_queue | cpu.on_cpu | other over 5 ms | ASH |")
print("|---|---|---|---|---|---|---|---|")
for s in ("b:s64", "h:s64", "b:in64", "b:join64", "b:up64"):
    for c in ("pool", "warm", "cold", "ask"):
        r = at[(c, s, "open", 3)]
        w = {k: v["total_us"] / 1000 for k, v in r["waits"].items() if not k.startswith("idle")}
        main = ("io.page_read", "sched.run_queue", "cpu.on_cpu")
        other = ", ".join(f"{k} {v:.0f} ms" for k, v in w.items() if k not in main and v > 5) or "-"
        print(f"| {c} | {s} | open | " + " | ".join(f"{w.get(k, 0):.0f} ms" for k in main) +
              f" | {other} | " + ", ".join(f"{k} {n}" for k, n in r["ash"].items()) + " |")
loads = collections.Counter(round(r["loadavg"]) for r in rows)
print("\nloadavg, rounded, slices:", sorted(loads.items()))
