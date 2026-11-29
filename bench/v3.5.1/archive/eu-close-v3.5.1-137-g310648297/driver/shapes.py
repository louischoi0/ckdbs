import re, sys, statistics as st, os
BASE = os.environ.get("BASE", "old"); TEST = os.environ.get("TEST", "new")
R = sys.argv[1]; cell = sys.argv[2]; minc = int(sys.argv[3]) if len(sys.argv) > 3 else 100
top = int(sys.argv[4]) if len(sys.argv) > 4 else 12


def rows(tag):
    d = {}
    for line in open(f"{R}/{tag}/stats.txt").read().splitlines()[2:]:
        p = line.split(None, 5)
        if len(p) < 6 or "sys." in p[5] or p[3] == "NULL":
            continue
        sh = re.sub(r"\s+", " ", p[5]).strip()
        k = (p[0], sh)
        c, s, cp = d.get(k, (0, 0, 0))
        d[k] = (c + int(p[1]), s + int(p[3]), cp + (int(p[2]) if p[2] != "NULL" else 0))
    return d


A = {a: [rows(f"{cell}_{BASE if a == 'old' else TEST}_r{k}") for k in (1, 2, 3) if os.path.exists(f"{R}/{cell}_{BASE if a == 'old' else TEST}_r{k}/stats.txt")] for a in ("old", "new")}
keys = set()
for a in A:
    for x in A[a]:
        keys.update(x)
out = []
for k in keys:
    v = {}
    for a in A:
        v[a] = [x[k][1] / x[k][0] for x in A[a] if k in x and x[k][0]]
        v[a + "c"] = [x[k][0] for x in A[a] if k in x]
        v[a + "k"] = [x[k][2] / x[k][0] for x in A[a] if k in x and x[k][0]]
    if not v["old"] or not v["new"] or max(v["oldc"]) < minc:
        continue
    mo, mn = st.median(v["old"]), st.median(v["new"])
    sp = (max(v["old"]) - min(v["old"])) / mo * 100 if len(v["old"]) > 1 else float("nan")
    tot = mo * st.median(v["oldc"])
    out.append((tot, k, mo, mn, (mn - mo) / mo * 100, sp, st.median(v["oldc"]), st.median(v["oldk"]), st.median(v["newk"])))
out.sort(reverse=True)
for t, k, mo, mn, d, sp, c, ko, kn in out[:top]:
    print(f"{k[0]:7} calls={c:8.0f} cpu old={mo:8.3f} new={mn:8.3f} {d:+6.1f}% floor={sp:5.1f}% comp old={ko:.2f} new={kn:.2f} | {k[1][:95]}")
