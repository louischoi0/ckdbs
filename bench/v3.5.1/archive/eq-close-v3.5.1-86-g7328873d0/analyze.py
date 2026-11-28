import json,glob,os,statistics as S,sys
R=os.environ['HOME']+'/eq-close-run/json'
KINDS=['order-status','stock-level','payment','new-order','delivery','mix']
def load(tag):
    out={}
    for r in (1,2,3):
        p=f'{R}/r{r}-{tag}.json'
        if os.path.exists(p):
            d=json.load(open(p))
            if not d.get('failed'): out[r]={ph['name']:ph for ph in d['phases']}
    return out
def lat(ph,k):
    if k=='mix':
        return ph['latency']
    return ph['kinds'][k] if k in ph.get('kinds',{}) else ph['latency']
def flush(ph):
    for e in ph.get('events',[]):
        if e['name']=='commit.wal_flush': return e['count'],e['total_us']
    return 0,0
def phase_of(rs,k):
    return {r:rs[r]['mix' if k=='mix' else k] for r in rs}
def med(xs): return S.median(xs)
cells=['kds-old-group','kds-new-group','kds-old-strict','kds-new-strict','pg']
D={c:load(c) for c in cells}
def stat(c,k,f):
    return [f(phase_of(D[c],k)[r],k) for r in sorted(D[c])]
print('rounds',{c:sorted(D[c]) for c in cells})
for k in KINDS:
    print(f'\n## {k}')
    print('cell | n rounds | ops/round | p0 | p25 | p50 | p95 | p99 | mean | rate(1e6/mean) | wal_flush n/op | wal_flush us/op | commit us/op (breakdown) | rounds means')
    for c in cells:
        if not D[c]: continue
        P=phase_of(D[c],k)
        def m(key): return med([lat(P[r],k)[key] for r in P])
        means=[lat(P[r],k)['mean_us'] for r in P]
        ops=[lat(P[r],k)['ops'] for r in P]
        fl=[flush(P[r]) for r in P]
        npo=med([a/max(1,o) for (a,b),o in zip(fl,ops)])
        upo=med([b/max(1,o) for (a,b),o in zip(fl,ops)])
        com=med([(P[r].get('breakdown') or {}).get('commit') or 0 for r in P])
        print(f"{c} | {len(P)} | {med(ops):.0f} | {m('p0_us'):.1f} | {m('p25_us'):.1f} | {m('p50_us'):.1f} | {m('p95_us'):.1f} | {m('p99_us'):.1f} | {med(means):.1f} | {1e6/med(means):.0f} | {npo:.2f} | {upo:.1f} | {com:.1f} | {[round(x,1) for x in means]}")
