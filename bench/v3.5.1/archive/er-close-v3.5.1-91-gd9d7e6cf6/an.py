import json,glob,os,re,statistics as S,sys
R=os.path.expanduser('~/er-close-run/json')
def load(cell,eng):
    out={}
    for p in sorted(glob.glob(f'{R}/r*-{cell}-{eng}.json')):
        r=int(re.search(r'/r(\d+)-',p).group(1))
        d=json.load(open(p))
        if d.get('failed'): out[r]=None; continue
        out[r]={ph['name']:ph for ph in d['phases']}
        out[r]['_checks']=all(c['ok'] for c in d['checks'])
    return out
def med(x): return S.median(x)
def row(D,ph):
    rs=[r for r in D if D[r] and ph in D[r]]
    if not rs: return None
    L=[D[r][ph]['latency'] for r in rs]
    m=[l['mean_us'] for l in L]
    cpu=[D[r][ph].get('server_cpu_us_per_op') for r in rs]
    cpu=[c for c in cpu if c is not None]
    return dict(n=len(rs),ops=med([l['ops'] for l in L]),p0=med([l['p0_us'] for l in L]),p25=med([l['p25_us'] for l in L]),
      p50=med([l['p50_us'] for l in L]),p95=med([l['p95_us'] for l in L]),p99=med([l['p99_us'] for l in L]),
      mean=med(m),means=m,spread=(max(m)-min(m))/med(m) if med(m) else 0,cpu=med(cpu) if cpu else None,
      tp=med([D[r][ph].get('throughput_ops') or 0 for r in rs]))
def verdict(o,n):
    if not o['mean']: return 0,0,'n/a (mean 0)'
    d=(n['mean']-o['mean'])/o['mean']; fl=max(o['spread'],n['spread'])
    return d,fl,('inside noise' if abs(d)<=fl else ('RESOLVABLE '+('faster' if d<0 else 'SLOWER')))
def phases(cell):
    for eng in ('old','new'):
        D=load(cell,eng)
        for r in D:
            if D[r]: return [k for k in D[r] if not k.startswith('_')]
    return []
if __name__=='__main__':
    cells=sys.argv[1:]
    for c in cells:
        O=load(c,'old'); N=load(c,'new'); P=load(c,'pg')
        print(f'\n### {c}  rounds old={sorted(O)} new={sorted(N)} pg={sorted(P)}  checks old={[O[r] and O[r]["_checks"] for r in O]} new={[N[r] and N[r]["_checks"] for r in N]}')
        print('phase | arm | n | ops | p0 | p25 | p50 | p95 | p99 | mean | rate/s(1e6/mean) | srv cpu us/op | spread | round means')
        for ph in phases(c):
            ro,rn,rp=row(O,ph),row(N,ph),row(P,ph)
            for nm,x in (('OLD',ro),('NEW',rn),('PG',rp)):
                if x: print(f"{ph} | {nm} | {x['n']} | {x['ops']:.0f} | {x['p0']:.1f} | {x['p25']:.1f} | {x['p50']:.1f} | {x['p95']:.1f} | {x['p99']:.1f} | {x['mean']:.1f} | {1e6/x['mean'] if x['mean'] else 0:.0f} | {x['cpu'] if x['cpu'] is None else round(x['cpu'],1)} | {x['spread']*100:.0f}% | {[round(m,1) for m in x['means']]}")
            if ro and rn:
                d,fl,v=verdict(ro,rn)
                s=f"{ph} | DELTA NEW/OLD {d*100:+.1f}% (x{(rn['mean']/ro['mean']) if ro['mean'] else 0:.2f}) | floor {fl*100:.0f}% | {v}"
                if rp: s+=f" | PG mean {rp['mean']:.1f}, NEW/PG {rn['mean']/rp['mean']:.2f}"
                print(s)
