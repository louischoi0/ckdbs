"""The update p99 pooled over the light cell's runs, permuted inside each run: python3 -I pool.py DIR"""
import json, random, sys
from statistics import mean


def pool(arm, runs, n=50000):
    groups = []
    for f in runs:
        rows = json.load(open(f"{sys.argv[1]}/{f}.json"))
        p99 = lambda arms: [r["lat"]["update"]["p99"] for r in rows if r["arm"] in arms]
        groups.append((p99((arm,)), p99(("base", "base2"))))
    diff = lambda gs: sum(len(a) * (mean(a) - mean(b)) for a, b in gs) / sum(len(a) for a, _ in gs)
    was, hits = diff(groups), 0
    random.seed(3)
    for _ in range(n):
        drawn = []
        for a, b in groups:
            x = a + b
            random.shuffle(x)
            drawn.append((x[:len(a)], x[len(a):]))
        hits += diff(drawn) >= was
    print(f"{arm} against base over {', '.join(runs)}: {was:+.0f} us, p {hits / n:.3f}")


pool("manual", ("light", "light2", "light3"))
pool("auto", ("light", "light3"))
