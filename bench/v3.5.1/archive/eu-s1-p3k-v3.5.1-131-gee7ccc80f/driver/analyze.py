#!/usr/bin/env python3
"""EU-S1 G1 analysis: runs/<cell>_<arm>_r<k>/{stats.txt,out.json} -> markdown."""
import json, os, re, statistics as st, sys

R = sys.argv[1]
ARMS = ["old", "new", "off"]
CELLS = ["s5c1", "s5c4", "s1c1"]
REPS = [1, 2, 3]
PT_TABLES = ["s5_warehouses", "s5_districts", "s5_customers", "s5_items", "s5_stock", "s5_orders"]
PT_RE = re.compile(r"^SELECT (.+) FROM (\w+) WHERE (\w+) = \d+$")


def rows(tag):
    out = []
    for line in open(f"{R}/{tag}/stats.txt").read().splitlines()[2:]:
        p = line.split(None, 5)
        if len(p) < 4:
            continue
        kind, calls, comp, cpu = p[0], int(p[1]), p[2], p[3]
        shape = re.sub(r"\s+", " ", p[5]).strip() if len(p) == 6 else ""
        out.append(dict(kind=kind, calls=calls, comp=None if comp == "NULL" else int(comp),
                        cpu=None if cpu == "NULL" else int(cpu), shape=shape))
    return out


def agg(rs, pred, f):
    c = sum(r["calls"] for r in rs if pred(r) and r[f] is not None)
    s = sum(r[f] for r in rs if pred(r) and r[f] is not None)
    return (s / c if c else None), sum(r["calls"] for r in rs if pred(r))


def user(r):
    return "FROM sys." not in r["shape"] and "sys." not in r["shape"].split(" FROM ")[-1][:4]


def sel_all(r): return r["kind"] == "SELECT" and "sys." not in r["shape"]
def kind_is(k): return lambda r: r["kind"] == k and "sys." not in r["shape"]
def point_tbl(t):
    def f(r):
        m = PT_RE.match(r["shape"])
        return r["kind"] == "SELECT" and m is not None and m.group(2) == t
    return f
def point_any(r):
    m = PT_RE.match(r["shape"])
    return r["kind"] == "SELECT" and m is not None and m.group(2) in PT_TABLES
def s1_bar(r): return r["kind"] == "SELECT" and r["shape"].startswith("SELECT * FROM s1_daily_bars WHERE id = ")
def s1_join(r): return r["kind"] == "SELECT" and r["shape"].startswith("SELECT b.close s.ticker e.code FROM s1_daily_bars AS b JOIN")


def med(v):
    v = [x for x in v if x is not None]
    return st.median(v) if v else None


def fmt(v, n=3):
    return "n/a" if v is None else f"{v:.{n}f}"


def cell_stats(cell, arm, preds):
    """per-rep values for each (name, field) -> list over reps"""
    res = {}
    for k in REPS:
        tag = f"{cell}_{arm}_r{k}"
        if not os.path.exists(f"{R}/{tag}/stats.txt"):
            continue
        rs = rows(tag)
        for name, pred in preds.items():
            for f in ("comp", "cpu"):
                v, c = agg(rs, pred, f)
                res.setdefault((name, f), []).append(v)
                res.setdefault((name, "calls"), []).append(c)
    return res


def span(v):
    v = [x for x in v if x is not None]
    return f"{fmt(med(v))} [{fmt(min(v))}-{fmt(max(v))}]" if v else "n/a"


def spread_pct(v):
    v = [x for x in v if x is not None]
    return (max(v) - min(v)) / med(v) * 100 if v and med(v) else None


out = []
P = out.append

preds5 = {"SELECT all": sel_all, "point selects (6 shapes)": point_any}
for t in PT_TABLES:
    preds5[f"point {t}"] = point_tbl(t)
preds5.update({"UPDATE": kind_is("UPDATE"), "INSERT": kind_is("INSERT"), "DELETE": kind_is("DELETE")})
preds1 = {"SELECT all": sel_all, "read-bar-lookup shape": s1_bar, "read-join-point shape": s1_join,
          "UPDATE": kind_is("UPDATE"), "INSERT": kind_is("INSERT"), "DELETE": kind_is("DELETE")}

summary = {}
for cell in CELLS:
    preds = preds1 if cell == "s1c1" else preds5
    data = {a: cell_stats(cell, a, preds) for a in ARMS}
    P(f"\n### {cell}: server CPU and compile per call, median of 3 [min-max], microseconds a call\n")
    P("| class | calls (OLD run 1) | metric | OLD | NEW | NEW-off | NEW vs OLD | NEW-off vs OLD | OLD spread |")
    P("|---|---|---|---|---|---|---|---|---|")
    for name in preds:
        for f, lab in (("cpu", "cpu_us/call"), ("comp", "compile_us/call")):
            o, n, x = (data[a].get((name, f), []) for a in ARMS)
            if not o:
                continue
            mo, mn, mx = med(o), med(n), med(x)
            d = lambda a, b: "n/a" if (a is None or b is None or not b) else f"{(a - b) / b * 100:+.1f} %"
            calls = data["old"].get((name, "calls"), [0])[0]
            P(f"| {name} | {calls} | {lab} | {span(o)} | {span(n)} | {span(x)} | {d(mn, mo)} | {d(mx, mo)} | {fmt(spread_pct(o),1)} % |")
            summary[(cell, name, f)] = (mo, mn, mx, spread_pct(o), o, n, x)

    # throughput / latency
    if cell.startswith("s5"):
        P(f"\n**{cell} throughput** (median of 3 [min-max])\n")
        P("| arm | new orders/min | mix tps (ops/s) | mix p50 us | mix p99 us |")
        P("|---|---|---|---|---|")
        for a in ARMS:
            no, tp, p50, p99 = [], [], [], []
            for k in REPS:
                p = f"{R}/{cell}_{a}_r{k}/out.json"
                if not os.path.exists(p):
                    continue
                j = json.load(open(p))
                no.append(j["meta"]["mix"]["new_orders_per_minute"])
                ph = [x for x in j["phases"] if x["name"] == "mix"][0]
                tp.append(ph["throughput_ops"]); p50.append(ph["latency"]["p50_us"]); p99.append(ph["latency"]["p99_us"])
            P(f"| {a} | {span(no).replace('0.0','0.0')} | {span(tp)} | {span(p50)} | {span(p99)} |")
    else:
        P(f"\n**{cell} eqbench per-phase p50 (us)** (median of 3 [min-max]; ops per phase in the column)\n")
        P("| phase | ops | p0 | p25 | p50 OLD | p50 NEW | p50 NEW-off | p95 OLD | p95 NEW | p99 OLD | p99 NEW |")
        P("|---|---|---|---|---|---|---|---|---|---|---|")
        for ph in ("read-bar-lookup", "read-join-point", "qps-bar-lookup-warm", "qps-point-join-warm", "qps-bar-lookup-cold", "qps-point-join-cold", "read-bar-range"):
            vals = {}
            for a in ARMS:
                for k in REPS:
                    p = f"{R}/{cell}_{a}_r{k}/out.json"
                    if not os.path.exists(p):
                        continue
                    j = json.load(open(p))
                    x = [y for y in j["phases"] if y["name"] == ph][0]["latency"]
                    for key in ("ops", "p0_us", "p25_us", "p50_us", "p95_us", "p99_us"):
                        vals.setdefault((a, key), []).append(x[key])
            g = lambda a, key: span(vals.get((a, key), []))
            P(f"| {ph} | {vals[('old','ops')][0]} | {g('old','p0_us')} | {g('old','p25_us')} | {g('old','p50_us')} | {g('new','p50_us')} | {g('off','p50_us')} | {g('old','p95_us')} | {g('new','p95_us')} | {g('old','p99_us')} | {g('new','p99_us')} |")

# checks
P("\n### eqbench checks\n")
bad, total = [], 0
for cell in CELLS:
    for a in ARMS:
        for k in REPS:
            p = f"{R}/{cell}_{a}_r{k}/out.json"
            if not os.path.exists(p):
                bad.append(f"{cell}_{a}_r{k}: no out.json"); continue
            j = json.load(open(p))
            for c in j["checks"]:
                total += 1
                if not c["ok"]:
                    bad.append(f"{cell}_{a}_r{k}: {c['name']} {c['detail']}")
            rc = open(f"{R}/{cell}_{a}_r{k}/rc").read().strip()
            if not rc.startswith("rc 0"):
                bad.append(f"{cell}_{a}_r{k}: {rc}")
P(f"{total} checks over {len(CELLS)*len(ARMS)*len(REPS)} runs; failures: {bad if bad else 'none'}")

# saving verdict
P("\n### Saving per select call, NEW vs OLD (EU-Q1 (a): server cpu_us a call, share of OLD's)\n")
P("| cell | class | OLD median cpu us | NEW median | saving us | share of OLD | OLD spread (floor) | NEW runs all below OLD's min? | outside floor |")
P("|---|---|---|---|---|---|---|---|---|")
for (cell, name, f), (mo, mn, mx, sp, o, n, x) in summary.items():
    if f != "cpu" or name in ("UPDATE", "INSERT", "DELETE"):
        continue
    if mo is None or mn is None:
        continue
    sav = mo - mn
    share = sav / mo * 100
    below = max(n) < min(o)
    P(f"| {cell} | {name} | {mo:.3f} | {mn:.3f} | {sav:.3f} | {share:.1f} % | {sp:.1f} % | {below} | {'yes' if abs(share) > sp and below else 'no'} |")
print("\n".join(out))
