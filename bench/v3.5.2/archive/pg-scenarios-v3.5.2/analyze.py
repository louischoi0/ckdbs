#!/usr/bin/env python3
"""Medians and spreads over the three rounds of run/json. Writes analysis.md beside this script.
Rule (EF-S2's): rate = 1e6 / mean latency for scenarios 2-4 statements; scenario 1 uses each phase's
or sweep cell's own qps; spread = (max - min) / median over the rounds; ratio = KDS over PostgreSQL."""
import json, math, os, statistics, sys
R = os.path.dirname(os.path.abspath(__file__)); J = os.path.join(R, 'run', 'json')
out = []
def P(*a): out.append(' '.join(str(x) for x in a))
def load(tag):
    xs = []
    for r in (1, 2, 3):
        f = os.path.join(J, f'r{r}-{tag}.json')
        if os.path.exists(f):
            xs.append(json.load(open(f)))
    return xs
def med(v):
    v = [x for x in v if x is not None]
    if not v: return None, None
    m = statistics.median(v)
    return m, ((max(v) - min(v)) / m * 100 if m else 0.0)
def ph(d, name):
    for x in d['phases']:
        if x['phase'] == name: return x
    return None
def fmt(x, nd=1):
    if x is None: return '-'
    return f'{x:,.{nd}f}'
def rat(a, b):
    return '-' if a is None or b is None or b == 0 else f'{a / b:.2f}x'
def cell(m, s, nd=1, unit=''):
    return '-' if m is None else f'{fmt(m, nd)}{unit} ({s:.1f}%)'

# ---------------- scenario 1
def s1_tables(ktag, ptag, title):
    K = load(ktag); G = load(ptag)
    if not K or not G: P(f'\n(no data for {ktag}/{ptag})'); return
    P(f'\n## S1 {title}: {ktag} ({len(K)} runs) vs {ptag} ({len(G)} runs)\n')
    names = [x['phase'] for x in K[0]['phases'] if ph(G[0], x['phase'])]
    P('| phase | ops | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | KDS elapsed | PG elapsed |'); P('|' + '---|' * 11)
    for n in names:
        kq = med([ph(d, n)['qps'] for d in K]); gq = med([ph(d, n)['qps'] for d in G])
        k50 = med([ph(d, n)['p50_us'] for d in K]); k99 = med([ph(d, n)['p99_us'] for d in K])
        g50 = med([ph(d, n)['p50_us'] for d in G]); g99 = med([ph(d, n)['p99_us'] for d in G])
        ke = med([ph(d, n)['elapsed_s'] for d in K]); ge = med([ph(d, n)['elapsed_s'] for d in G])
        P(f'| {n} | {ph(K[0], n)["ops"]} | {cell(*kq)} | {cell(*gq)} | {rat(kq[0], gq[0])} | {cell(*k50)} | {cell(*k99)} | {cell(*g50)} | {cell(*g99)} | {fmt(ke[0],3)} s | {fmt(ge[0],3)} s |')
    tot_k = med([sum(ph(d, n)['elapsed_s'] for n in names) for d in K]); tot_g = med([sum(ph(d, n)['elapsed_s'] for n in names) for d in G])
    ld = [n for n in names if n.startswith('load-')]
    lk = med([sum(ph(d, n)['elapsed_s'] for n in ld) for d in K]); lg = med([sum(ph(d, n)['elapsed_s'] for n in ld) for d in G])
    P(f'\nsum of common phases: KDS {cell(*tot_k, 2, " s")} PG {cell(*tot_g, 2, " s")} ratio(PG/KDS time) {tot_g[0] / tot_k[0]:.2f}x')
    P(f'load phases: KDS {cell(*lk, 2, " s")} PG {cell(*lg, 2, " s")} ratio {lg[0] / lk[0]:.2f}x')
    # sweep
    P('\n| shape | detail | KDS warm | PG warm | ratio | KDS cabin | PG cabin(index) | ratio | KDS warm p50 | PG warm p50 |'); P('|' + '---|' * 10)
    for i, sh in enumerate(K[0]['meta']['qps_sweep']):
        name = sh['shape']
        def g(ds, case, key='qps'):
            v = []
            for d in ds:
                for s in d['meta']['qps_sweep']:
                    if s['shape'] == name and s.get(case): v.append(s[case][key])
            return med(v)
        kw, gw, kc, gc = g(K, 'warm'), g(G, 'warm'), g(K, 'cabin'), g(G, 'cabin')
        P(f'| {name} | {sh["detail"]} | {cell(*kw)} | {cell(*gw)} | {rat(kw[0], gw[0])} | {cell(*kc)} | {cell(*gc)} | {rat(kc[0], gc[0])} | {fmt(g(K,"warm","p50_us")[0])} µs | {fmt(g(G,"warm","p50_us")[0])} µs |')
    P('\n| write batch | KDS rows/s | PG rows/s | ratio |'); P('|---|---|---|---|')
    for i, w in enumerate(K[0]['meta']['write_sweep']):
        kw = med([d['meta']['write_sweep'][i]['qps'] for d in K]); gw = med([d['meta']['write_sweep'][i]['qps'] for d in G])
        P(f'| {w["batch"]} | {cell(*kw, 0)} | {cell(*gw, 0)} | {rat(kw[0], gw[0])} |')
    P('\n| connections | KDS qps | PG qps | ratio |'); P('|---|---|---|---|')
    for i, w in enumerate(K[0]['meta']['concurrency_sweep']):
        kw = med([d['meta']['concurrency_sweep'][i]['qps'] for d in K]); gw = med([d['meta']['concurrency_sweep'][i]['qps'] for d in G])
        P(f'| {w["connections"]} | {cell(*kw)} | {cell(*gw)} | {rat(kw[0], gw[0])} |')
    P('\nverify_problems KDS:', [d['meta'].get('verify_problems') for d in K], 'PG:', [d['meta'].get('verify_problems') for d in G])

# ---------------- scenario 2
S2_READS = ['cargo-lookup', 'credit-lookup', 'capacity-read', 'recipe-read']
S2_WRITES = ['freight-insert', 'charge-insert', 'operation-update', 'org-update']
def s2_parts(d):
    att = ph(d, 'booking')['ops']
    tot = lambda ns: sum(ph(d, n)['mean_us'] * ph(d, n)['ops'] for n in ns) / att
    return {'reads': tot(S2_READS), 'writes': tot(S2_WRITES), 'commit': tot(['commit']), 'booking': ph(d, 'booking')['mean_us']}
def s2():
    G = load('pg-s2-b1')
    P('\n## S2 one booker\n')
    P('| cell | runs | tps | ratio | reads/attempt | writes/attempt | commit/attempt | booking mean | commit mean | commit p50 | commit p99 | verify failures | rejected % |'); P('|' + '---|' * 13)
    gt = med([d['meta']['tps'] for d in G]) if G else (None, None)
    for tag in ('b1-s2-c1-g', 'b1-s2-c1-s', 'pg-s2-b1'):
        K = load(tag)
        if not K: continue
        t = med([d['meta']['tps'] for d in K]); parts = [s2_parts(d) for d in K]
        pm = {k: med([p[k] for p in parts]) for k in parts[0]}
        cm = med([ph(d, 'commit')['mean_us'] for d in K]); c50 = med([ph(d, 'commit')['p50_us'] for d in K]); c99 = med([ph(d, 'commit')['p99_us'] for d in K])
        vf = [d['meta'].get('verify', {}).get('failures') for d in K]
        rej = [100 * (d['meta']['outcomes']['rejected-capacity'] + d['meta']['outcomes']['rejected-credit']) / ph(d, 'booking')['ops'] for d in K]
        P(f'| {tag} | {len(K)} | {cell(*t)} | {rat(t[0], gt[0])} | {cell(*pm["reads"])} | {cell(*pm["writes"])} | {cell(*pm["commit"])} | {cell(*pm["booking"])} | {cell(*cm)} | {cell(*c50)} | {cell(*c99)} | {vf} | {[round(x,1) for x in rej]} |')
    P('\nper statement, mean / p50 / p99 (median of runs):\n')
    P('| phase | KDS g mean | KDS g p50 | KDS g p99 | KDS s p50 | PG mean | PG p50 | PG p99 |'); P('|' + '---|' * 8)
    Kg, Ks = load('b1-s2-c1-g'), load('b1-s2-c1-s')
    for n in S2_READS + S2_WRITES + ['commit', 'booking']:
        f = lambda ds, k: med([ph(d, n)[k] for d in ds])[0] if ds else None
        P(f'| {n} | {fmt(f(Kg,"mean_us"))} | {fmt(f(Kg,"p50_us"))} | {fmt(f(Kg,"p99_us"))} | {fmt(f(Ks,"p50_us"))} | {fmt(f(G,"mean_us"))} | {fmt(f(G,"p50_us"))} | {fmt(f(G,"p99_us"))} |')
    P('\n### KDS multi-booker cells\n')
    P('| cell | runs | tps | verify failures | conflicted | retries |'); P('|---|---|---|---|---|---|')
    for tag in ('s2-c1-g', 's2-c8-g', 's2-c8-s'):
        K = load(tag)
        if K:
            P(f'| {tag} (8 bookers) | {len(K)} | {cell(*med([d["meta"]["tps"] for d in K]))} | {[d["meta"]["verify"]["failures"] for d in K]} | {[d["meta"]["outcomes"]["conflicted"] for d in K]} | {[d["meta"]["retries"] for d in K]} |')
    for tag in ['rr-s2-c1-g', 'rr-s2-c8-g'] + [f'x-b{b}-s2-c8-{m}' for b in (1, 2, 4, 16, 32) for m in 'gs']:
        f = os.path.join(J, tag + '.json')
        if os.path.exists(f):
            d = json.load(open(f))
            P(f'| {tag} | 1 | {d["meta"]["tps"]:,.1f} | {d["meta"]["verify"]["failures"]} of {d["meta"]["verify"]["checks"]} | {d["meta"]["outcomes"]["conflicted"]} | {d["meta"]["retries"]} |')

# ---------------- scenario 3
def s3():
    P('\n## S3 library (rate = 1e6/mean)\n')
    for N in (200, 1000, 10000):
        for M in ('none', 'all'):
            K = load(f's3-n{N}-{M}'); G = load(f'pg-s3-n{N}-{M}')
            if not K or not G: continue
            P(f'\n### {N} loans, index {M} (KDS {len(K)} runs, PG {len(G)} runs)\n')
            P('| shape | KDS mean | PG mean | KDS qps | PG qps | ratio | KDS p50 | KDS p99 | PG p50 | PG p99 | read |'); P('|' + '---|' * 11)
            logs = []
            for x in K[0]['phases']:
                n = x['phase']
                if n in ('ddl', 'load') or n.startswith('load') or n.startswith('index') or not ph(G[0], n): continue
                km = med([ph(d, n)['mean_us'] for d in K]); gm = med([ph(d, n)['mean_us'] for d in G])
                r = gm[0] / km[0]; logs.append(math.log(r))
                rd = 'no claim' if max(km[1], gm[1]) > 20 else ('inside spread' if abs(r - 1) * 100 < max(km[1], gm[1]) else ('KDS ahead' if r > 1 else 'PG ahead'))
                f = lambda ds, k: med([ph(d, n)[k] for d in ds])[0]
                P(f'| {n} | {cell(*km)} µs | {cell(*gm)} µs | {1e6/km[0]:,.0f} | {1e6/gm[0]:,.0f} | {r:.2f}x | {fmt(f(K,"p50_us"))} | {fmt(f(K,"p99_us"))} | {fmt(f(G,"p50_us"))} | {fmt(f(G,"p99_us"))} | {rd} |')
            P(f'\ngeometric mean {math.exp(sum(logs)/len(logs)):.3f}x over {len(logs)} shapes; verify_problems {[d["meta"].get("verify_problems") for d in K]}')

# ---------------- scenario 4
def s4():
    K = load('s4'); G = load('pg-s4')
    if not K or not G: return
    P(f'\n## S4 trading days (rate = 1e6/mean; KDS {len(K)} runs, PG {len(G)} runs)\n')
    P('| day | group | arm | KDS mean | PG mean (day 1) | KDS qps | PG qps | ratio vs PG | arm over off | KDS p50 | read |'); P('|' + '---|' * 11)
    for day in (1, 2, 3):
        for grp in ('open', 'board', 'tape200', 'tape1k', 'tape10k', 'pk', 'close'):
            gm = med([ph(d, f'd1-{grp}[pg]')['mean_us'] for d in G]) if ph(G[0], f'd1-{grp}[pg]') else (None, None)
            off = med([ph(d, f'd{day}-{grp}[off]')['mean_us'] for d in K])
            for arm in ('off', 'on', 'declared'):
                n = f'd{day}-{grp}[{arm}]'
                if not ph(K[0], n): continue
                km = med([ph(d, n)['mean_us'] for d in K]); p50 = med([ph(d, n)['p50_us'] for d in K])
                r = gm[0] / km[0] if (gm[0] and day == 1) else None
                rd = ''
                if r:
                    sp = max(km[1], gm[1]); rd = 'no claim' if sp > 20 else ('inside spread' if abs(r - 1) * 100 < sp else ('KDS ahead' if r > 1 else 'PG ahead'))
                P(f'| {day} | {grp} | {arm} | {cell(*km)} µs | {cell(*gm) if day == 1 else "-"} | {1e6/km[0]:,.0f} | {fmt(1e6/gm[0],0) if (gm[0] and day==1) else "-"} | {"-" if r is None else f"{r:.2f}x"} | {off[0]/km[0]:.2f}x | {fmt(p50[0])} µs | {rd} |')
    P('\nserver CPU s (per run):'); [P(' ', json.dumps(d['server_cpu_s'])) for d in K]
    P('\nverify:', [[(v['day'], v['statements'], len(v['mismatches'])) for v in d['verify']] for d in K])
    for d in K:
        h = d['final']['on']['header']; P('final on header:', {k: h[k] for k in ('managed', 'pages_committed', 'creates', 'extends', 'drops')})
        P('  on entries:', [(e['rel_name'], e['column'], e['state'], e['pages']) for e in d['final']['on']['entries']])
        first = [(e['t_wall_s'], e['day'], e['tag'], e['on']['header']['creates']) for e in d['evidence'] if e['on'] and int(e['on']['header']['creates']) > 0][:1]
        P('  first create seen:', first)
    P('PG explain:', json.dumps(G[0].get('explain'))[:600])

s1_tables('s1-c1-g', 'pg-s1', '60,480 bars, cores=1 group')
s1_tables('s1-c1-s', 'pg-s1', '60,480 bars, cores=1 strict')
s1_tables('s1-c8-g', 'pg-s1', '60,480 bars, cores=8 group')
for n in (252, 1008, 10080):
    s1_tables(f's1s-n{n}-c1-g', f'pg-s1s-n{n}', f'{n} bars, cores=1 group')
s2(); s3(); s4()
open(os.path.join(R, 'analysis.md'), 'w').write('\n'.join(out) + '\n')
print('\n'.join(out) if '-v' in sys.argv else f'wrote {len(out)} lines')
