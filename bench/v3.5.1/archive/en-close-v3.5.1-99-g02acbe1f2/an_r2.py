#!/usr/bin/env python3
import json, statistics as st, sys
D = sys.argv[1] if len(sys.argv) > 1 else 'out-r2'
CELLS = ['hot-2c-relaxed','hot-4c-relaxed','hot-8c-relaxed','hot-4c-group','upd-4c-relaxed','upd-1c-1000','select-1c-1000','insert-4c-1000']
def load(c, arm):
    return [json.load(open(f'{D}/r{i}-{c}-{arm}.json')) for i in range(1, 6)]
def lw(d):
    r = [x for x in d['wait_stats']['rows'] if x[0] is None and x[1] == 'app.lock_wait']
    return (int(r[0][3]), int(r[0][4]), int(r[0][5])) if r else (0, 0, 0)
def sp(v): return (max(v) - min(v)) / st.median(v)
print("| cell | OLD /s (spread) | NEW3 /s (spread) | NEW3/OLD | OLD range | NEW3 range | srv CPU/op OLD / NEW3 (spread) | max latency of any run OLD / NEW3 | runs with op >100 ms OLD / NEW3 | refused OLD / NEW3 | verify OLD / NEW3 | lock waits OLD / NEW3 (count, total, longest) |")
print("|---|"+"---|"*11)
for c in CELLS:
    o, n = load(c, 'old'), load(c, 'new')
    def f(ds):
        t = [d['tps'] for d in ds]; cp = [d['srv_cpu_us_per_op'] for d in ds]
        l = [lw(d) for d in ds]
        return dict(t=t, cp=cp, mx=max(d['lat_ns']['max'] for d in ds)/1e6, g100=sum(d['lat_ns']['max'] > 100e6 for d in ds),
                    ref=sum(d['refused'] for d in ds), v=sum(d['verify_ok'] for d in ds), n=sum(x[0] for x in l), tot=sum(x[1] for x in l)/1000, lm=max(x[2] for x in l)/1000)
    a, b = f(o), f(n)
    mo, mn = st.median(a['t']), st.median(b['t'])
    print(f"| {c} | {mo:,.0f} ({sp(a['t'])*100:.0f} %) | {mn:,.0f} ({sp(b['t'])*100:.0f} %) | {(mn/mo-1)*100:+.1f} % | {min(a['t']):,.0f} to {max(a['t']):,.0f} | {min(b['t']):,.0f} to {max(b['t']):,.0f} | {st.median(a['cp']):.2f} / {st.median(b['cp']):.2f} us ({sp(a['cp'])*100:.0f} % / {sp(b['cp'])*100:.0f} %) | {a['mx']:,.1f} / {b['mx']:,.1f} ms | {a['g100']} / {b['g100']} | {a['ref']:,} / {b['ref']:,} | {a['v']}/5 / {b['v']}/5 | {a['n']:,}, {a['tot']:,.1f} ms, {a['lm']:.1f} ms / {b['n']:,}, {b['tot']:,.1f} ms, {b['lm']:.1f} ms |")
print("\nPer round (tps; max op ms; lock wait max ms)\n")
print("| cell | arm | r1 | r2 | r3 | r4 | r5 |\n|---|---|---|---|---|---|---|")
for c in CELLS:
    for arm in ('old', 'new'):
        ds = load(c, arm)
        print(f"| {c} | {'OLD' if arm=='old' else 'NEW3'} | " + " | ".join(f"{d['tps']:,.0f}; {d['lat_ns']['max']/1e6:,.1f}; {lw(d)[2]/1000:.1f}" for d in ds) + " |")
print("\nLatency distribution (median over rounds of each round's statistic, us)\n")
print("| cell | arm | ops | p0 | p25 | p50 | p95 | p99 | mean |\n|---|---|---|---|---|---|---|---|---|")
for c in CELLS:
    for arm in ('old', 'new'):
        ds = load(c, arm)
        m = lambda k: st.median(d['lat_ns'][k] for d in ds)/1000
        print(f"| {c} | {'OLD' if arm=='old' else 'NEW3'} | {ds[0]['lat_ns']['ops']} | {m('p0'):.1f} | {m('p25'):.1f} | {m('p50'):.1f} | {m('p95'):.1f} | {m('p99'):.1f} | {m('mean'):.1f} |")
