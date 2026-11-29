#!/usr/bin/env python3
"""EU-Sz analysis: runs/<cell>_<arm>_r<k>/{stats.txt,out.json} -> markdown (OLD vs NEW)."""
import json, os, re, statistics as st, sys

R = sys.argv[1]
ARMS = ["old", "new"]
CELLS = os.environ.get("CELLS", "s5c1 s5c4 s1c1 s1c4 s0c1 s2c1 s3c1 s4c1").split()
BASE = os.environ.get("BASE", "old"); TEST = os.environ.get("TEST", "new")
real = lambda a: BASE if a == "old" else TEST
W = {"SELECT": 0.45, "UPDATE": 0.25, "INSERT": 0.20, "DELETE": 0.10}
PT_RE = re.compile(r"^SELECT (.+) FROM (\w+) WHERE (\w+) = \d+$")
PT5 = ["s5_warehouses", "s5_districts", "s5_customers", "s5_items", "s5_stock", "s5_orders"]


def reps(cell, arm):
    return [k for k in (1, 2, 3) if os.path.exists(f"{R}/{cell}_{real(arm)}_r{k}/stats.txt")]


def rows(tag):
    out = []
    for line in open(f"{R}/{tag}/stats.txt").read().splitlines()[2:]:
        p = line.split(None, 5)
        if len(p) < 4:
            continue
        shape = re.sub(r"\s+", " ", p[5]).strip() if len(p) == 6 else ""
        out.append(dict(kind=p[0], calls=int(p[1]), comp=None if p[2] == "NULL" else int(p[2]),
                        cpu=None if p[3] == "NULL" else int(p[3]), shape=shape))
    return out


def agg(rs, pred, f):
    sel = [r for r in rs if pred(r) and "sys." not in r["shape"]]
    c = sum(r["calls"] for r in sel if r[f] is not None)
    s = sum(r[f] for r in sel if r[f] is not None)
    return (s / c if c else None), sum(r["calls"] for r in sel)


def kind(k): return lambda r: r["kind"] == k
def point_tbl(t): return lambda r: r["kind"] == "SELECT" and (m := PT_RE.match(r["shape"])) is not None and m.group(2) == t
def point_any5(r): return r["kind"] == "SELECT" and (m := PT_RE.match(r["shape"])) is not None and m.group(2) in PT5
def point_eq(r): return r["kind"] == "SELECT" and PT_RE.match(r["shape"]) is not None
def s1_bar(r): return r["kind"] == "SELECT" and r["shape"].startswith("SELECT * FROM s1_daily_bars WHERE id = ")
def s1_join(r): return r["kind"] == "SELECT" and r["shape"].startswith("SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN")


def med(v):
    v = [x for x in v if x is not None]
    return st.median(v) if v else None


def fmt(v, n=3): return "n/a" if v is None else f"{v:.{n}f}"


def span(v):
    v = [x for x in v if x is not None]
    return f"{fmt(med(v))} [{fmt(min(v))}-{fmt(max(v))}]" if v else "n/a"


def spread(v):
    v = [x for x in v if x is not None]
    return (max(v) - min(v)) / med(v) * 100 if len(v) > 1 and med(v) else None


def pct(a, b): return "n/a" if (a is None or not b) else f"{(a - b) / b * 100:+.1f} %"


out, P = [], None
P = out.append
S = {}  # (cell, class, field) -> (old list, new list)

for cell in CELLS:
    if not reps(cell, "old"):
        continue
    if cell.lstrip("b").startswith("s5"):
        preds = {"SELECT all": kind("SELECT"), "6 point selects": point_any5}
        for t in PT5:
            preds[f"point {t}"] = point_tbl(t)
    elif cell.lstrip("b").startswith("s1"):
        preds = {"SELECT all": kind("SELECT"), "read-bar-lookup shape": s1_bar, "read-join-point shape": s1_join}
    else:
        preds = {"SELECT all": kind("SELECT"), "single-equality selects": point_eq}
    preds.update({"UPDATE": kind("UPDATE"), "INSERT": kind("INSERT"), "DELETE": kind("DELETE")})
    data = {a: {} for a in ARMS}
    for a in ARMS:
        for k in reps(cell, a):
            rs = rows(f"{cell}_{real(a)}_r{k}")
            for name, pr in preds.items():
                for f in ("cpu", "comp"):
                    v, c = agg(rs, pr, f)
                    data[a].setdefault((name, f), []).append(v)
                    data[a].setdefault((name, "calls"), []).append(c)
    nrep = len(reps(cell, "old"))
    P(f"\n### {cell}: server cpu_us and compile_us per call, median of {nrep} [min-max]\n")
    P("| class | calls (OLD run 1) | metric | OLD | NEW | NEW vs OLD | OLD spread (floor) | NEW spread | NEW runs all below OLD's min | resolved outside floor |")
    P("|---|---|---|---|---|---|---|---|---|---|")
    for name in preds:
        for f, lab in (("cpu", "cpu_us"), ("comp", "compile_us")):
            o, n = data["old"].get((name, f), []), data["new"].get((name, f), [])
            if not o or all(x is None for x in o):
                continue
            mo, mn = med(o), med(n)
            calls = data["old"][(name, "calls")][0]
            if not calls:
                continue
            sp = spread(o)
            d = (mn - mo) / mo * 100 if mo else 0
            sep = "below" if max(n) < min(o) else ("above" if min(n) > max(o) else "no")
            res = "yes" if sep != "no" and sp is not None and abs(d) > sp and len(o) > 1 else ("range only" if sep != "no" else "no")
            P(f"| {name} | {calls} | {lab} | {span(o)} | {span(n)} | {pct(mn, mo)} | {fmt(sp,1)} % | {fmt(spread(n),1)} % | {sep} | {res} |")
            S[(cell, name, f)] = (o, n, mo, mn, sp, calls, data["new"][(name, "calls")][0])

# W
P("\n### W measured (EU section 2): W = sum_k w_k * r_k / c_k, r = OLD - NEW cpu_us per call, c = OLD cpu_us per call, medians\n")
P("| cell | kind (weight) | c_k OLD us | r_k us | r_k / c_k | w_k * r_k / c_k | r_k floor (OLD spread of c_k) |")
P("|---|---|---|---|---|---|---|")
Wsum = {}
for cell in CELLS:
    tot, have = 0.0, False
    for k, w in W.items():
        key = (cell, k if k != "SELECT" else "SELECT all", "cpu")
        if key not in S:
            continue
        o, n, mo, mn, sp, calls, _ = S[key]
        r = mo - mn
        share = r / mo
        tot += w * share
        have = True
        P(f"| {cell} | {k} ({w}) | {mo:.3f} | {r:+.3f} | {share*100:+.1f} % | {w*share*100:+.2f} % | {fmt(sp,1)} % |")
    if have:
        P(f"| {cell} | **W** | | | | **{tot*100:+.2f} %** | |")
        Wsum[cell] = tot

# checks
P("\n### eqbench checks\n")
bad, total, nrun = [], 0, 0
for cell in CELLS:
    for a in ARMS:
        for k in (1, 2, 3):
            p = f"{R}/{cell}_{real(a)}_r{k}/out.json"
            if not os.path.exists(f"{R}/{cell}_{real(a)}_r{k}"):
                continue
            nrun += 1
            if not os.path.exists(p):
                bad.append(f"{cell}_{real(a)}_r{k}: no out.json")
                continue
            j = json.load(open(p))
            for c in j["checks"]:
                total += 1
                if not c["ok"]:
                    bad.append(f"{cell}_{real(a)}_r{k}: {c['name']} {c['detail']}")
            rc = open(f"{R}/{cell}_{real(a)}_r{k}/rc").read().strip()
            if not rc.startswith("rc 0"):
                bad.append(f"{cell}_{real(a)}_r{k}: {rc}")
P(f"{total} checks over {nrun} runs; failures: {bad if bad else 'none'}")

# s5 throughput
for cell in [c for c in CELLS if "s5c" in c]:
    if not reps(cell, "old"):
        continue
    P(f"\n### {cell} throughput (median [min-max])\n")
    P("| arm | new orders/min | mix ops/s | mix p50 us | mix p99 us | runs |")
    P("|---|---|---|---|---|---|")
    T = {}
    for a in ARMS:
        no, tp, p50, p99 = [], [], [], []
        for k in reps(cell, a):
            p = f"{R}/{cell}_{real(a)}_r{k}/out.json"
            if not os.path.exists(p):
                continue
            j = json.load(open(p))
            no.append(j["meta"]["mix"]["new_orders_per_minute"])
            ph = [x for x in j["phases"] if x["name"] == "mix"][0]
            tp.append(ph["throughput_ops"]); p50.append(ph["latency"]["p50_us"]); p99.append(ph["latency"]["p99_us"])
        T[a] = no
        P(f"| {a} | {fmt(med(no),0)} [{fmt(min(no),0)}-{fmt(max(no),0)}] | {fmt(med(tp),0)} [{fmt(min(tp),0)}-{fmt(max(tp),0)}] | {span(p50)} | {span(p99)} | {', '.join(f'{x:.0f}' for x in no)} |")
    P(f"\nnew orders/min NEW vs OLD {pct(med(T['new']), med(T['old']))}; OLD spread {fmt(spread(T['old']),1)} %, NEW spread {fmt(spread(T['new']),1)} %")

# phases for every non-s5 cell: p50 (+ p0/p25/p95/p99 for OLD and NEW), medians over reps
for cell in CELLS:
    if cell.lstrip("b").startswith("s5") or not reps(cell, "old"):
        continue
    ph = {}
    for a in ARMS:
        for k in reps(cell, a):
            p = f"{R}/{cell}_{real(a)}_r{k}/out.json"
            if not os.path.exists(p):
                continue
            j = json.load(open(p))
            for x in j["phases"]:
                L = x["latency"]
                for key in ("ops", "p0_us", "p25_us", "p50_us", "p95_us", "p99_us"):
                    ph.setdefault((x["name"], a, key), []).append(L.get(key))
    names = []
    for key in ph:
        if key[0] not in names:
            names.append(key[0])
    P(f"\n### {cell} client latency per phase (us), median over runs [min-max]; p50 change and OLD p50 spread (floor)\n")
    P("| phase | ops | p0 OLD/NEW | p25 OLD/NEW | p50 OLD | p50 NEW | p50 change | OLD p50 spread | p95 OLD/NEW | p99 OLD/NEW |")
    P("|---|---|---|---|---|---|---|---|---|---|")
    for nme in names:
        g = lambda a, key: ph.get((nme, a, key), [])
        m = lambda a, key: fmt(med(g(a, key)), 1)
        P(f"| {nme} | {m('old','ops').replace('.0','')} | {m('old','p0_us')} / {m('new','p0_us')} | {m('old','p25_us')} / {m('new','p25_us')} | {span(g('old','p50_us'))} | {span(g('new','p50_us'))} | {pct(med(g('new','p50_us')), med(g('old','p50_us')))} | {fmt(spread(g('old','p50_us')),1)} % | {m('old','p95_us')} / {m('new','p95_us')} | {m('old','p99_us')} / {m('new','p99_us')} |")

print("\n".join(out))
