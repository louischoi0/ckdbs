"""S4's summary figures: extra.py s4.json S1/s1.json S1/topup.json S3/s3.json."""
import json, sys
s4, s1, top = (json.load(open(p)) for p in sys.argv[1:4])
BAR = 1.15
def rs(c, x, y, k="p50"):
    f = lambda a: [b[k] for b in sorted(c["blocks"], key=lambda b: b["round"]) if b["arm"] == a]
    return [p / q for p, q in zip(f(x), f(y))]
cells = [(n, k, c, r) for n, r in s4["relations"].items() for k, c in r["cells"].items()]
p50 = lambda c, a: c["pooled"][a]["p50"]
o = [p50(c, "ordered") for _, _, c, _ in cells]
print("cells", len(cells), "ordered p50", min(o), max(o), "p99 max", max(c["pooled"]["ordered"]["p99"] for _, _, c, _ in cells))
print("ordered pages, entries read most", max(v["ordered"]["index_scanned"] for _, _, c, _ in cells for v in c["verify"]))
for x, y in (("plain", "ordered"), ("scan", "ordered"), ("plain", "scan")):
    win = [(n, k) for n, k, c, _ in cells if min(rs(c, x, y)) >= BAR]
    lose = [(n, k) for n, k, c, _ in cells if max(rs(c, x, y)) <= 1 / BAR]
    agree = sum(min(rs(c, x, y, "p99")) > 1 and max(rs(c, x, y, "qps")) < 1 for n, k, c, _ in cells if (n, k) in win)
    print(f"{y} beats {x} at {len(win)}, loses at {len(lose)}; of the wins p99 and qps agree every round at {agree}")
    print("   loses:", lose)
reg = sorted(((p50(c, "ordered") / min(p50(c, "plain"), p50(c, "scan")), p50(c, "ordered") - min(p50(c, "plain"), p50(c, "scan")), n, k) for n, k, c, _ in cells), reverse=True)
print("ordered over the better of plain and scan, worst", reg[:4], "most us", max(x[1] for x in reg))
print("ordered over plain worst", max((p50(c, "ordered") / p50(c, "plain"), n, k) for n, k, c, _ in cells), "most us", max(p50(c, "ordered") - p50(c, "plain") for _, _, c, _ in cells))
for name, res in (("s1", s1), ("topup", top)):
    for rn, r in res["relations"].items():
        got = [(c["matched"], k, round(p50(c, "index")), round(p50(c, "scan"))) for k, c in r["cells"].items() if not c["limit"] and min(rs(c, "index", "scan")) >= BAR]
        print(name, rn, "smallest reply where the walk wins by the bar, no LIMIT:", min(got) if got else None)
# S3's cells without a LIMIT (s3.json): the plain `LIMIT` losses are PLAN-AG-001's.
s3 = json.load(open(sys.argv[4]))
free = [(n, k, c) for n, r in s3["relations"].items() for k, c in r["cells"].items() if not c["limit"]]
print("S3 counted cells without a LIMIT:", len(free), "today's arm the worse:", sum(c["best"] == "scan" for _, _, c in free))
for share in ("1.0%", "5.0%"):
    past = []
    for n, k, c in free:
        w = [x["cells"][k]["price"] for x in s3["relations"][n]["states"]["own"] if x["sampler"] == "random" and x["rung"] == share]
        assert len(w) == 1, (n, k, share)
        if 1 + (c["loss"] - 1) * w[0] > BAR:
            past.append((n, k))
    print(f"  random leaves {share}: expected p50 past 15 % at", len(past), past)
