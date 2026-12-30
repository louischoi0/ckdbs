"""Every cell wrong past 5 % at samples of 9 leaves (1 % of 901) and up: extra2.py S3.json"""
import json, sys
d = json.load(open(sys.argv[1]))
for name, r in d["relations"].items():
    for state, reads in r["states"].items():
        for x in reads:
            if x["leaves"] >= 45 and x["leaves"] < x["of"]:
                bad = {k: round(v["price"], 3) for k, v in x["cells"].items() if v["price"] > .05}
                if bad: print(name, "|", state, "|", x["sampler"], x["rung"], x["leaves"], x["rows"], bad)
print("counted", sum(len(r["cells"]) for r in d["relations"].values()), "left out", sum(len(r["left_out"]) for r in d["relations"].values()), "read", sum(r["read"] for r in d["relations"].values()))
for rung in ("0.1%", "1.0%", "5.0%"):
    for s in ("random", "spaced"):
        for state in ("own", "before", "after"):
            t = w = 0; names = []
            for name, r in d["relations"].items():
                if name == "clustered": continue
                x = next(x for x in r["states"][state] if x["rung"] == rung and x["sampler"] == s)
                t += len(x["cells"]); b = [k for k, v in x["cells"].items() if v["price"] > .05]; w += len(b); names += [f"{name} {k}" for k in b]
            print(rung, s, state, "scattered", w, "of", t, names if rung != "0.1%" else "")
