"""One-sided p of a figure over several relinked runs, their orders together."""
import json, os, statistics as st, sys
sys.path.insert(0, os.environ["TREE"] + "/tools")
import key_ab_001_close as ka
f = lambda r: r["lat"]["order_status"]["p99"]
a, b = [], []
for path in sys.argv[1:]:
    rows = [r for r in json.load(open(path)) if r.get("config") == "C02" and r.get("part") != "waits" and not r["sampled"]]
    a += [f(r) for r in rows if r["arm"] == "A"]; b += [f(r) for r in rows if r["arm"] == "B"]
print("order_status p99", len(a), len(b), "means", round(st.mean(a)), round(st.mean(b)), f"{100*(st.mean(b)/st.mean(a)-1):+.2f} %", "medians", st.median(a), st.median(b), "p", ka.worse(a, b, False))
