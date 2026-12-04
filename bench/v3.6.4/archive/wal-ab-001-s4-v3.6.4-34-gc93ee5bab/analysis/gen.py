import json, os
R = '/home/ukjin/bench-runs/wal-ab-001/s4/run/'
OUT = '/home/ukjin/bench-runs/wal-ab-001/s4/an/tables/'
os.makedirs(OUT, exist_ok=True)
CELLS = "c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b".split()
GROUPS = [("c1", 1, "group"), ("c2", 2, "group"), ("c4", 4, "group"), ("c8", 8, "group"), ("c4s", 4, "strict"), ("c4r", 4, "relaxed")]
ARM = lambda t: 'B' if t.endswith('-b') else 'A'


def fi(x):
    return format(int(round(x)), ',')


def load(tag):
    d = R + tag + '/'
    w = json.load(open(d + 'window.json'))
    o = json.load(open(d + 'out.json'))
    m = next(p for p in o['phases'] if p['name'] == 'mix')
    t0, t1 = w['window_start_unix'], w['window_start_unix'] + w['window_s']
    S = [json.loads(l) for l in open(d + 'gcsamples.jsonl')]
    S = [s for s in S if 'err' not in s and t0 <= s['t'] <= t1]
    return w, o, m, S


C = {}
for t in CELLS:
    w, o, m, S = load(t)
    C[t] = dict(w=w, o=o, m=m, S=S)


def grp(t):
    return t.split('-')[0]


def sp(s):
    return {(r[0], r[1]): r[2:] for r in s['spans']}


def spans(t):
    S = C[t]['S']
    sa, sb = sp(S[0]), sp(S[-1])
    commits = w3 = w4 = other = 0
    for (core, name), v in sb.items():
        if core is None:
            continue
        u = sa.get((core, name), [0, 0, 0])
        if name == 'commits':
            commits += v[0] - u[0]
        elif name == 'w3_sync_wait':
            w3 += v[1] - u[1]
        elif name == 'w4_sync':
            w4 += v[1] - u[1]
        elif name in ('w1_drain', 'w2_flush', 'w5_resume'):
            other += v[1] - u[1]
    return commits, w3, w4, other


# --- latency table
lines = ["| cell | arm | cores, durability | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | operations | failed | checks |", "|---|---|---|---|---|---|---|---|---|---|---|---|---|---|"]
for g, c, d in GROUPS:
    for t in CELLS:
        if grp(t) != g:
            continue
        m = C[t]['m']; L = m['latency']; o = C[t]['o']
        ok = sum(1 for k in o['checks'] if k['ok'])
        lines.append("| %s | %s | %d, `%s` | %s tps | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %.2f ms | %s µs | %s | %d failed | %d of %d |" % (
            t, ARM(t), c, d, fi(m['throughput_ops']), L['p0_us']/1000, L['p25_us']/1000, L['p50_us']/1000, L['p95_us']/1000, L['p99_us']/1000, L['max_us']/1000,
            fi(m['server_cpu_us_per_op']), fi(L['ops']), o['meta']['mix']['transactions_failed'], ok, len(o['checks'])))
open(OUT + 'latency.md', 'w').write('\n'.join(lines) + '\n')

# --- A/A interval table
lines = ["| group | A1 | A2 | A/A interval (low to high) | width, of the lower | B | B against the interval | B against A1, A2 |", "|---|---|---|---|---|---|---|---|"]
for g, c, d in GROUPS:
    a = [t for t in CELLS if grp(t) == g and ARM(t) == 'A']
    b = [t for t in CELLS if grp(t) == g and ARM(t) == 'B'][0]
    ra = [C[t]['m']['throughput_ops'] for t in a]
    rb = C[b]['m']['throughput_ops']
    if len(a) == 2:
        lo, hi = min(ra), max(ra)
        pos = 'inside' if lo <= rb <= hi else ('above by %.1f %% of the interval width' % (100 * (rb - hi) / (hi - lo)) if rb > hi else 'below by %.1f %% of the interval width' % (100 * (lo - rb) / (hi - lo)))
        lines.append("| %s (%d cores, `%s`) | %s tps | %s tps | %s to %s tps | %.1f %% | %s tps | %s | %+.1f %%, %+.1f %% |" % (
            g, c, d, fi(ra[0]), fi(ra[1]), fi(lo), fi(hi), 100 * (hi - lo) / lo, fi(rb), pos, 100 * (rb - ra[0]) / ra[0], 100 * (rb - ra[1]) / ra[1]))
    else:
        lines.append("| %s (%d cores, `%s`) | %s tps | no A2 (cut by the plan) | no interval | - | %s tps | not readable against an interval | %+.1f %% against the one A |" % (g, c, d, fi(ra[0]), fi(rb), 100 * (rb - ra[0]) / ra[0]))
open(OUT + 'aa.md', 'w').write('\n'.join(lines) + '\n')

# --- span / CPU / wait-out table
lines = ["| cell | commits | `w3_sync_wait` + `w4_sync` a commit | `w1_drain` + `w2_flush` + `w5_resume` a commit |", "|---|---|---|---|"]
for t in CELLS:
    if grp(t) == 'c4r':
        lines.append("| %s | 0 parked commits (`relaxed` parks none) | - | - |" % t)
        continue
    cm, w3, w4, ot = spans(t)
    lines.append("| %s | %s commits | %s µs (`w3` %s µs, `w4` %s µs) | %s µs |" % (t, fi(cm), fi((w3 + w4) / cm), fi(w3 / cm), fi(w4 / cm), fi(ot / cm)))
open(OUT + 'spans.md', 'w').write('\n'.join(lines) + '\n')

# span A/A interval
lines = ["| group | A1, the two spans a commit | A2 | interval | B | B against the interval |", "|---|---|---|---|---|---|"]
for g, c, d in GROUPS:
    if g == 'c4r':
        continue
    a = [t for t in CELLS if grp(t) == g and ARM(t) == 'A']
    b = [t for t in CELLS if grp(t) == g and ARM(t) == 'B'][0]
    f = lambda t: (lambda cm, w3, w4, o: (w3 + w4) / cm)(*spans(t))
    va = [f(t) for t in a]; vb = f(b)
    if len(va) == 2:
        lo, hi = min(va), max(va)
        pos = 'inside' if lo <= vb <= hi else ('above' if vb > hi else 'below')
        lines.append("| %s (%d cores, `%s`) | %s µs | %s µs | %s to %s µs | %s µs | %s |" % (g, c, d, fi(va[0]), fi(va[1]), fi(lo), fi(hi), fi(vb), pos))
    else:
        lines.append("| %s (%d cores, `%s`) | %s µs | no A2 | none | %s µs | not readable (%+.1f %% against the one A) |" % (g, c, d, fi(va[0]), fi(vb), 100 * (vb - va[0]) / va[0]))
open(OUT + 'spansaa.md', 'w').write('\n'.join(lines) + '\n')

# --- ASH
lines = ["| cell | ASH samples | by class | `commit.wal_flush` an operation (exact) | `sched.run_queue` an operation | `app.lock_wait` an operation |", "|---|---|---|---|---|---|"]
for t in CELLS:
    w = C[t]['w']; ops = C[t]['m']['latency']['ops']
    a = w['ash']
    cls = {}
    ev = {}
    tot = 0
    for g in a['groups']:
        cls[g[3]] = cls.get(g[3], 0) + g[4]
        ev[g[2]] = ev.get(g[2], 0) + g[4]
        tot += g[4]
    top = sorted(cls.items(), key=lambda kv: -kv[1])[:4]
    ws = {e['name']: e['total_us'] for e in C[t]['m']['events']}
    # wait_stats rows: core,event,class,count,total_us (as the window printed them); window.json holds deltas
    def ex(e):
        return ws.get(e, 0) / ops
    io = sum(v for k, v in ws.items() if k.startswith('sysio.')) / ops
    lines.append("| %s | %s samples | %s | %s µs | %s µs | %s µs |" % (
        t, fi(a['samples']), ', '.join('%s %.0f %%' % (k, 100.0 * v / tot) for k, v in top), fi(ex('commit.wal_flush')), fi(ex('sched.run_queue')), fi(ex('app.lock_wait'))))
open(OUT + 'ash.md', 'w').write('\n'.join(lines) + '\n')

# per-event ASH top 3 (events) for each cell
lines = ["| cell | top events by ASH samples |", "|---|---|"]
for t in CELLS:
    a = C[t]['w']['ash']
    ev = {}
    tot = 0
    for g in a['groups']:
        ev[g[2]] = ev.get(g[2], 0) + g[4]
        tot += g[4]
    top = sorted(ev.items(), key=lambda kv: -kv[1])[:5]
    lines.append("| %s | %s |" % (t, ', '.join('%s %.1f %%' % (k, 100.0 * v / tot) for k, v in top)))
open(OUT + 'ashev.md', 'w').write('\n'.join(lines) + '\n')

# lock waits, ash_dropped
for t in CELLS:
    a = C[t]['w']['ash']['meta']
    if a.get('ash_dropped') != '0':
        print('ASH dropped in', t, a)
print('ok')
