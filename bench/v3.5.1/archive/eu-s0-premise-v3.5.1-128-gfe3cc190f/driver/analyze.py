#!/usr/bin/env python3
"""EU-S0 analysis: reads runs/<cell>/{stats.txt,meta.txt,out.json}, prints markdown."""
import json, os, re, statistics, sys

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "runs")
KINDS = ["select", "update", "insert", "delete"]
WT = {"select": 0.45, "update": 0.25, "insert": 0.20, "delete": 0.10}
SCEN = ["s0", "s1", "s2", "s3", "s4", "s5"]
READ_SCEN = {"s1", "s3", "s4"}
WRITE_SCEN = {"s0", "s2", "s5"}


def load_stats(cell):
    rows = []
    for line in open(f"{R}/{cell}/stats.txt").read().splitlines()[2:]:
        p = line.split(None, 5)
        if len(p) < 6:
            continue
        kind, calls, comp, cpu, tot, shape = p
        rows.append(dict(kind=kind.upper(), calls=int(calls), comp=None if comp == "NULL" else int(comp),
                         cpu=None if cpu == "NULL" else int(cpu), tot=None if tot == "NULL" else int(tot), shape=shape.strip()))
    return rows


def load_spike(cell):
    d = {}
    for line in open(f"{R}/{cell}/meta.txt"):
        p = line.split()
        if len(p) >= 3 and p[0] == "eu_spike":
            d[p[1]] = int(p[2])
    return d


def load_out(cell):
    try:
        return json.load(open(f"{R}/{cell}/out.json"))
    except Exception:
        return None


def is_sys(shape):
    return bool(re.search(r"\bsys\.", shape))


def per_kind(cell):
    rows = load_stats(cell)
    sp = load_spike(cell)
    res = {}
    for k in KINDS:
        K = k.upper()
        rs = [r for r in rows if r["kind"] == K and not is_sys(r["shape"])]
        calls = sum(r["calls"] for r in rs)
        cpu = sum(r["cpu"] or 0 for r in rs)
        cr = [r for r in rs if r["comp"] is not None]
        ccalls = sum(r["calls"] for r in cr)
        comp = sum(r["comp"] for r in cr)
        g = lambda part, what: sp.get(f"eu_{k}_{part}_{what}", 0)
        res[k] = dict(calls=calls, cpu=cpu, comp=comp, ccalls=ccalls, nshape=len(rs),
                      sp={part: (g(part, "ns"), g(part, "calls")) for part in
                          ["compile", "compile_where", "written_first", "resolve", "materialize"]})
    return res, rows


def f(x, n=2):
    return "-" if x is None else f"{x:.{n}f}"


def pct(x):
    return "-" if x is None else f"{100 * x:.1f}%"


CUTS = {  # cut -> kind -> (spike part)
    "P1 written-first": {k: "written_first" for k in KINDS},
    "P2 resolve": {k: "resolve" for k in KINDS},
    "P3a exec::Compile (SELECT only)": {"select": "compile"},
    "P3b +CompileWhere (upd/del)": {"select": "compile", "update": "compile_where", "delete": "compile_where"},
    "materialize (kept parse)": {k: "materialize" for k in KINDS},
}


def r_of(pk, kind, cut):
    part = CUTS[cut].get(kind)
    if part is None or pk[kind]["calls"] == 0:
        return 0.0 if pk[kind]["calls"] else None
    ns = pk[kind]["sp"][part][0]
    return ns / pk[kind]["calls"] / 1000.0


def W_of(pk, cut):
    w = 0.0
    cov = 0.0
    for k in KINDS:
        if pk[k]["calls"] == 0 or pk[k]["cpu"] == 0:
            continue
        c = pk[k]["cpu"] / pk[k]["calls"]
        r = r_of(pk, k, cut)
        w += WT[k] * r / c
        cov += WT[k]
    return w, cov


def pool(cells_kinds):
    """cells_kinds: list of (cell, kinds-allowed). Returns pooled per-kind dict."""
    out = {k: dict(calls=0, cpu=0, comp=0, ccalls=0, nshape=0,
                   sp={p: [0, 0] for p in ["compile", "compile_where", "written_first", "resolve", "materialize"]}) for k in KINDS}
    for cell, allowed in cells_kinds:
        pk, _ = per_kind(cell)
        for k in allowed:
            for key in ["calls", "cpu", "comp", "ccalls", "nshape"]:
                out[k][key] += pk[k][key]
            for p, (ns, c) in pk[k]["sp"].items():
                out[k]["sp"][p][0] += ns
                out[k]["sp"][p][1] += c
    return out


def main():
    cores = {1: "c1", 4: "c4"}
    pooled_all = {}
    pooled_mix = {}
    for n, tag in cores.items():
        cells = [f"{s}_{tag}" for s in SCEN if os.path.exists(f"{R}/{s}_{tag}/out.json")]
        pooled_all[n] = pool([(c, KINDS) for c in cells])
        mixc = []
        for c in cells:
            s = c.split("_")[0]
            ks = []
            if s in READ_SCEN:
                ks.append("select")
            if s in WRITE_SCEN:
                ks += ["update", "insert", "delete"]
            mixc.append((c, ks))
        pooled_mix[n] = pool(mixc)

    print("## A. Per cell, per kind (whole run, sys.* excluded)\n")
    print("| cell | kind | calls | shapes | c_k cpu_us/call | compile_us/call (stats; n/a where NULL) | spike exec::Compile | spike CompileWhere | spike written_first (n calls) | spike resolve | spike materialize |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for n, tag in cores.items():
        for s in SCEN:
            cell = f"{s}_{tag}"
            if not os.path.exists(f"{R}/{cell}/out.json"):
                continue
            pk, _ = per_kind(cell)
            for k in KINDS:
                d = pk[k]
                if d["calls"] == 0:
                    continue
                sp = d["sp"]
                pc = lambda part: f(sp[part][0] / d["calls"] / 1000, 3)
                print(f"| {cell} | {k} | {d['calls']} | {d['nshape']} | {f(d['cpu']/d['calls'])} | "
                      f"{f(d['comp']/d['ccalls']) if d['ccalls'] else 'NULL'} | {pc('compile')} (n={sp['compile'][1]}) | {pc('compile_where')} (n={sp['compile_where'][1]}) | "
                      f"{pc('written_first')} (n={sp['written_first'][1]}) | {pc('resolve')} (n={sp['resolve'][1]}) | {pc('materialize')} (n={sp['materialize'][1]}) |")

    print("\n## B. Shares r_k/c_k and W per cut\n")
    for label, P in (("pooled over all six cells (call-weighted)", pooled_all), ("driver-mix pool (SELECT from s1,s3,s4; UPDATE/INSERT/DELETE from s0,s2,s5)", pooled_mix)):
        for n in (1, 4):
            if n not in P:
                continue
            pk = P[n]
            print(f"\n### cores={n}, {label}\n")
            print("| cut | " + " | ".join(f"{k} r (us)" for k in KINDS) + " | " + " | ".join(f"{k} share" for k in KINDS) + " | W | covered weight |")
            print("|---|" + "---|" * 10)
            cs = {k: (pk[k]["cpu"] / pk[k]["calls"] if pk[k]["calls"] else None) for k in KINDS}
            print("| c_k (cpu_us/call), calls | " + " | ".join(f"{f(cs[k])} ({pk[k]['calls']})" for k in KINDS) + " | | | | | | |")
            for cut in CUTS:
                rs = [r_of(pk, k, cut) for k in KINDS]
                sh = [(rs[i] / cs[k] if rs[i] is not None and cs[k] else None) for i, k in enumerate(KINDS)]
                w, cov = W_of(pk, cut)
                print(f"| {cut} | " + " | ".join(f(r, 3) for r in rs) + " | " + " | ".join(pct(x) for x in sh) + f" | {pct(w)} | {cov:.2f} |")
            comp = {k: (pk[k]["comp"] / pk[k]["ccalls"] if pk[k]["ccalls"] else None) for k in KINDS}
            print("| stats compile_us/call (compile_us column) | " + " | ".join(f(comp[k]) for k in KINDS) + " | " + " | ".join(pct(comp[k] / cs[k] if comp[k] and cs[k] else None) for k in KINDS) + " | | |")

    print("\n## C. Per-cell W (cells holding all four kinds show covered weight 1.00)\n")
    print("| cell | " + " | ".join(CUTS) + " |")
    print("|---|" + "---|" * len(CUTS))
    for n, tag in cores.items():
        for s in SCEN:
            cell = f"{s}_{tag}"
            if not os.path.exists(f"{R}/{cell}/out.json"):
                continue
            pk, _ = per_kind(cell)
            cells = []
            for cut in CUTS:
                w, cov = W_of(pk, cut)
                cells.append(f"{pct(w)} (cov {cov:.2f})")
            print(f"| {cell} | " + " | ".join(cells) + " |")

    print("\n## D. Per-cell share table, every cut and kind (cpu line)\n")
    print("| cell | kind | P1 | P2 | P3 (compile or CompileWhere) | materialize | stats compile_us |")
    print("|---|---|---|---|---|---|---|")
    for n, tag in cores.items():
        for s in SCEN:
            cell = f"{s}_{tag}"
            if not os.path.exists(f"{R}/{cell}/out.json"):
                continue
            pk, _ = per_kind(cell)
            for k in KINDS:
                d = pk[k]
                if not d["calls"]:
                    continue
                c = d["cpu"] / d["calls"]
                p3 = r_of(pk, k, "P3b +CompileWhere (upd/del)")
                comp = d["comp"] / d["ccalls"] if d["ccalls"] else None
                print(f"| {cell} | {k} | {pct(r_of(pk,k,'P1 written-first')/c)} | {pct(r_of(pk,k,'P2 resolve')/c)} | {pct(p3/c)} | {pct(r_of(pk,k,'materialize (kept parse)')/c)} | {pct(comp/c if comp else None)} |")

    print("\n## E. Repeat census: calls per shape row (SELECT/UPDATE/INSERT/DELETE, sys.* excluded)\n")
    print("| cell | shapes | calls | mean calls/shape | median | shapes < 10 calls | calls in shapes < 10 | min | max |")
    print("|---|---|---|---|---|---|---|---|---|")
    for n, tag in cores.items():
        for s in SCEN:
            cell = f"{s}_{tag}"
            if not os.path.exists(f"{R}/{cell}/out.json"):
                continue
            _, rows = per_kind(cell)
            rs = [r["calls"] for r in rows if r["kind"] in ("SELECT", "UPDATE", "INSERT", "DELETE") and not is_sys(r["shape"])]
            print(f"| {cell} | {len(rs)} | {sum(rs)} | {sum(rs)/len(rs):.0f} | {statistics.median(rs):.0f} | {sum(1 for x in rs if x<10)} | {sum(x for x in rs if x<10)} | {min(rs)} | {max(rs)} |")

    print("\n## F. Client p50 line: single-statement phases (eqbench JSON)\n")
    MAP = {
        "s0": {"trade-insert": "insert", "account-update": "update"},
        "s1": {"read-bar-lookup": "select", "read-join-point": "select", "read-bar-range": "select", "qps-bar-lookup-warm": "select", "qps-point-join-warm": "select"},
        "s3": {"pk-user": "select", "loans-by-user": "select", "join-loan-user": "select"},
        "s4": {"pk[declared]": "select", "tape200[declared]": "select"},
    }
    print("| cell | phase | kind | client p50 us | server cpu_us/op (eqbench) | r P1 | r P2 | r P3 (compile / CompileWhere) | share of p50: P2 | share of p50: P3 | share of p50: compile_us(stats) |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for n, tag in cores.items():
        for s, mp in MAP.items():
            cell = f"{s}_{tag}"
            o = load_out(cell)
            if not o:
                continue
            pk, _ = per_kind(cell)
            for ph in o["phases"]:
                if ph["name"] in mp:
                    k = mp[ph["name"]]
                    p50 = ph["latency"]["p50_us"]
                    r1 = r_of(pk, k, "P1 written-first")
                    r2 = r_of(pk, k, "P2 resolve")
                    r3 = r_of(pk, k, "P3b +CompileWhere (upd/del)")
                    comp = pk[k]["comp"] / pk[k]["ccalls"] if pk[k]["ccalls"] else None
                    print(f"| {cell} | {ph['name']} | {k} | {f(p50)} | {f(ph.get('server_cpu_us_per_op'))} | {f(r1,3)} | {f(r2,3)} | {f(r3,3)} | {pct(r2/p50)} | {pct(r3/p50)} | {pct(comp/p50 if comp else None)} |")

    # s5 transactions
    print("\n### s5 transaction phases (client p50 of a whole transaction; r summed over the transaction's statements is not separable by kind from the spike)\n")
    print("| cell | phase | ops | client p50 us | server cpu_us/op |")
    print("|---|---|---|---|---|")
    for n, tag in cores.items():
        o = load_out(f"s5_{tag}")
        if o:
            for ph in o["phases"]:
                print(f"| s5_{tag} | {ph['name']} | {ph['latency']['ops']} | {f(ph['latency']['p50_us'])} | {f(ph.get('server_cpu_us_per_op'))} |")

    print("\n## G. cores=4 / cores=1 per-call ratios\n")
    print("| scenario | kind | c_k c4/c1 | stats compile_us/call c1 | c4 | ratio | spike P3 (compile or CompileWhere) us/call c1 | c4 | ratio |")
    print("|---|---|---|---|---|---|---|---|---|")
    for s in SCEN:
        if not (os.path.exists(f"{R}/{s}_c1/out.json") and os.path.exists(f"{R}/{s}_c4/out.json")):
            continue
        a, _ = per_kind(f"{s}_c1")
        b, _ = per_kind(f"{s}_c4")
        for k in KINDS:
            if not a[k]["calls"] or not b[k]["calls"]:
                continue
            ca, cb = a[k]["cpu"] / a[k]["calls"], b[k]["cpu"] / b[k]["calls"]
            ma = a[k]["comp"] / a[k]["ccalls"] if a[k]["ccalls"] else None
            mb = b[k]["comp"] / b[k]["ccalls"] if b[k]["ccalls"] else None
            ra = r_of(a, k, "P3b +CompileWhere (upd/del)")
            rb = r_of(b, k, "P3b +CompileWhere (upd/del)")
            print(f"| {s} | {k} | {cb/ca:.2f} | {f(ma)} | {f(mb)} | {f(mb/ma if ma and mb else None)} | {f(ra,3)} | {f(rb,3)} | {f(rb/ra if ra and rb else None)} |")
    for n in (1, 4):
        pk = pooled_all[n]
    print("\nPooled (all six cells):\n")
    print("| kind | cpu/call c1 | c4 | ratio | stats compile/call c1 | c4 | ratio | spike P3 us/call c1 | c4 | ratio |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for k in KINDS:
        a, b = pooled_all[1], pooled_all[4]
        if not a[k]["calls"] or not b[k]["calls"]:
            continue
        ca, cb = a[k]["cpu"] / a[k]["calls"], b[k]["cpu"] / b[k]["calls"]
        ma = a[k]["comp"] / a[k]["ccalls"] if a[k]["ccalls"] else None
        mb = b[k]["comp"] / b[k]["ccalls"] if b[k]["ccalls"] else None
        ra = r_of(a, k, "P3b +CompileWhere (upd/del)")
        rb = r_of(b, k, "P3b +CompileWhere (upd/del)")
        print(f"| {k} | {f(ca)} | {f(cb)} | {cb/ca:.2f} | {f(ma)} | {f(mb)} | {f(mb/ma if ma and mb else None)} | {f(ra,3)} | {f(rb,3)} | {f(rb/ra if ra and rb else None)} |")

    print("\n## H. Spike overhead (s5, cores=1, plain vs spike, interleaved P1 S1 P2 S2)\n")
    print("| run | binary | new_orders_per_minute | mix p50 us | select compile_us/call | update compile_us/call | delete compile_us/call | select cpu/call | update cpu/call | insert cpu/call | delete cpu/call |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for cell in ["ov_P1", "ov_S1", "ov_P2", "ov_S2", "s5_c1"]:
        if not os.path.exists(f"{R}/{cell}/out.json"):
            continue
        o = load_out(cell)
        pk, _ = per_kind(cell)
        mix = [p for p in o["phases"] if p["name"] == "mix"][0]
        cm = lambda k: f(pk[k]["comp"] / pk[k]["ccalls"]) if pk[k]["ccalls"] else "-"
        cp = lambda k: f(pk[k]["cpu"] / pk[k]["calls"]) if pk[k]["calls"] else "-"
        print(f"| {cell} | {'plain' if 'P' in cell.split('_')[-1] else 'spike'} | {o['meta']['mix']['new_orders_per_minute']:.0f} | {f(mix['latency']['p50_us'])} | {cm('select')} | {cm('update')} | {cm('delete')} | {cp('select')} | {cp('update')} | {cp('insert')} | {cp('delete')} |")


def shapes():
    print("\n## I. Per-shape rows (calls >= 100, non-insert, sys.* excluded): compile_us/call, cpu_us/call, share\n")
    print("| cell | kind | calls | compile_us/call | cpu_us/call | compile share | shape (first 90 chars) |")
    print("|---|---|---|---|---|---|---|")
    for tag in ("c1", "c4"):
        for s in SCEN:
            cell = f"{s}_{tag}"
            if not os.path.exists(f"{R}/{cell}/out.json"):
                continue
            for r in load_stats(cell):
                if r["kind"] in ("SELECT", "UPDATE", "DELETE") and not is_sys(r["shape"]) and r["calls"] >= 100 and r["comp"] is not None:
                    c, m = r["cpu"] / r["calls"], r["comp"] / r["calls"]
                    print(f"| {cell} | {r['kind'].lower()} | {r['calls']} | {m:.2f} | {c:.2f} | {100*m/c:.0f}% | {r['shape'][:90].replace('|','/')} |")


main()
shapes()
