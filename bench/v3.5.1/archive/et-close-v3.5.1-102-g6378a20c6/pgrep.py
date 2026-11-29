import sys,statistics as S
sys.path.insert(0,'/home/ukjin/bench-runs/et/s2')
from ana import load
rs=[load(f'PG-r{r}') for r in (1,2,3)]
for ph in ('payment','new-order','order-status','stock-level','delivery'):
    g=lambda k:[r[ph][k] for r in rs]; m=S.median(g('mean'))
    print(ph,'mean %.1f (%s) spread %.0f%%'%(m,[round(x) for x in g('mean')],(max(g('mean'))-min(g('mean')))/m*100),'p0 %.1f p25 %.1f p50 %.1f p95 %.1f p99 %.1f'%tuple(S.median(g(k)) for k in ('p0','p25','p50','p95','p99')),'p50s',[round(x,1) for x in g('p50')],'tps %.0f'%(1e6/m))
