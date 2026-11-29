import glob,os,sys,json,statistics as S
sys.path.insert(0,'/home/ukjin/bench-runs/et/s2')
from ana import load,RUNS
def pool(prefixes,ph):
    out={}
    for v in ('old','new'):
        rs=[]
        for p in prefixes:
            for t in sorted(glob.glob(f'{RUNS}/{p}-{v}-r*')):
                if t.endswith('.host'): continue
                r=load(os.path.basename(t))
                if r and ph in r: rs.append(r[ph])
        out[v]=rs
    return out
if __name__=='__main__':
    prefixes=sys.argv[1].split(',')
    for ph in sys.argv[2].split(','):
        o=pool(prefixes,ph)
        for v in ('old','new'):
            rs=o[v]; g=lambda k:[x[k] for x in rs]; m=S.median(g('mean'))
            print(ph,v,'runs',len(rs),'ops',rs[0]['ops'],'mean %.1f (min %.1f max %.1f spread %.0f%%)'%(m,min(g('mean')),max(g('mean')),(max(g('mean'))-min(g('mean')))/m*100),'p0 %.1f p25 %.1f p50 %.1f p95 %.1f p99 %.1f'%tuple(S.median(g(k)) for k in('p0','p25','p50','p95','p99')),
              'p0range %.1f-%.1f p25range %.1f-%.1f p50range %.1f-%.1f'%(min(g('p0')),max(g('p0')),min(g('p25')),max(g('p25')),min(g('p50')),max(g('p50'))),'tps %.0f'%(1e6/m),'cpu %.1f'%S.median([x['srvcpu'] or 0 for x in rs]))
