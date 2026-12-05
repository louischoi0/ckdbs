import sys
from s1 import *
for rep in sys.argv[1:]:
    c,d=load(rep)
    s,e=meta(c)
    print('==',rep)
    for k in sorted(e):
        if k[0] in ('sched','load') or 'sched' in k[1] or 'contention' in k[0] :
            try:
                a=float(e[k]); b=float(s.get(k,0)); print('  %s.%s end=%s delta=%s'%(k[0],k[1],e[k],a-b))
            except Exception as ex:
                print('  %s.%s end=%s start=%s'%(k[0],k[1],e[k],s.get(k)))
