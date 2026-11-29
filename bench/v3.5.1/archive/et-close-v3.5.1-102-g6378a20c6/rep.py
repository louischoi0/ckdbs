import sys,glob,os,json,statistics as S
sys.path.insert(0,'/home/ukjin/bench-runs/et/s2')
from ana import load,RUNS,med,spread
def rounds(prefix,v):
    out=[]
    for t in sorted(glob.glob(f'{RUNS}/{prefix}-{v}-r*')):
        if t.endswith('.host'): continue
        r=load(os.path.basename(t))
        if r: out.append(r)
    return out
def f(x,n=1): return f'{x:,.{n}f}'
def cell(prefix,ph):
    L=[]
    for v in ('old','new'):
        rs=[r[ph] for r in rounds(prefix,v) if ph in r]
        if not rs: continue
        g=lambda k:[o[k] for o in rs]
        lives=[o.get('live') for o in rs]
        segsync=[o['d_seg']/o['d_syncs'] for o in rs if o.get('d_seg') is not None and o['d_syncs']]
        synsync=[o['d_synced']/o['d_syncs'] for o in rs if o.get('d_synced') is not None and o['d_syncs']]
        spc=[o['d_syncs']/o['ops'] for o in rs if 'd_syncs' in o]
        L.append(dict(v=v,n=len(rs),ops=rs[0]['ops'],wf=med(g('wf_commit')),wfs=spread(g('wf_commit')),wfl=g('wf_commit'),mean=med(g('mean')),means=spread(g('mean')),
           p0=med(g('p0')),p25=med(g('p25')),p50=med(g('p50')),p50s=spread(g('p50')),p95=med(g('p95')),p99=med(g('p99')),tps=1e6/med(g('mean')),
           segsync=segsync and med(segsync),synsync=synsync and med(synsync),spc=spc and med(spc),lives=lives,cpu=med([o['srvcpu'] for o in rs if o['srvcpu'] is not None] or [0]),p50l=g('p50'),p25l=g('p25'),p0l=g('p0')))
    return L
if __name__=='__main__':
    prefix=sys.argv[1]; phases=sys.argv[2].split(',')
    for ph in phases:
        for c in cell(prefix,ph):
            print(prefix,ph,c['v'],'n',c['n'],'wf/commit med %.1f (spread %.0f%%) %s'%(c['wf'],c['wfs'],[round(x) for x in c['wfl']]),'mean %.1f(sp %.0f%%) tps %.0f'%(c['mean'],c['means'],c['tps']),
              'p0 %.1f p25 %.1f p50 %.1f(sp %.0f%%) p95 %.1f p99 %.1f'%(c['p0'],c['p25'],c['p50'],c['p50s'],c['p95'],c['p99']),'p50s',[round(x) for x in c['p50l']],'seg/sync',c['segsync'],'synced/sync',c['synsync'],'syncs/commit',c['spc'],'live',c['lives'],'cpu %.1f'%c['cpu'],'p25s',[round(x) for x in c['p25l']],'p0s',[round(x) for x in c['p0l']])
