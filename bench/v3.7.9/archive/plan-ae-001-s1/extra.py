import json,sys,statistics as S
sys.path.insert(0,'/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001/tools')
import plan_ae_001_s1_report as R
d=json.load(open('/home/ukjin/bench-runs/plan-ae-001/s1/s1.json'))
rel=d['relations']
print('SAT')
for k,c in rel['n100k']['sat'].items():
    print(k,[round(x,2) for x in R.ratios(c,'index','scan','qps')],[round(x,2) for x in R.ratios(c,'index','scan','p50')],[round(b['busy'],2) for b in c['blocks']],[round(b['wall_s']*1e3,1) for b in c['blocks']])
print('SINGLE qps ratios'); 
for k in rel['n100k']['sat']:
    c=rel['n100k']['cells'][k]; print(k,[round(x,2) for x in R.ratios(c,'index','scan','qps')])
print('FIT')
coef={a:R.fit(rel['n100k']['cells'],100000,a) for a in('index','scan')}
for n,r in rel.items():
    for a in coef:
        e=[sum(x*y for x,y in zip(coef[a],R.counts(c,r['rows'],a)))/c['pooled'][a]['p50'] for c in r['cells'].values()]
        e0=[sum(x*y for x,y in zip(coef[a],R.counts(c,r['rows'],a)))/c['pooled'][a]['p50'] for c in r['cells'].values() if not c['limit']]
        print(n,a,'priced/measured all %.2f-%.2f nolimit %.2f-%.2f'%(min(e),max(e),min(e0),max(e0)))
print('SHARE5 no limit')
for n,r in rel.items():
    w=[(k,round(c['pooled']['index']['p50']/c['pooled']['scan']['p50'],2)) for k,c in r['cells'].items() if not c['limit'] and ((c['matched']/r['rows']<.05)!=(c['pooled']['index']['p50']<c['pooled']['scan']['p50']))]
    print(n,sum(not c['limit'] for c in r['cells'].values()),w)
print('WAITS')
for n,r in rel.items():
    for a in('none','index','scan'):
        w={};ash={};t=0
        for c in r['cells'].values():
            for b in c['blocks']:
                if b['arm']==a and 'waits' in b:
                    t+=b['wall_s']
                    for k,v in b['waits'].items():
                        x=w.setdefault(k,[0,0]);x[0]+=v[0];x[1]+=v[1]
                    for k,v in b['ash'].items(): ash[k]=ash.get(k,0)+v
        print(n,a,round(t,2),sorted(((v[1],v[0],k) for k,v in w.items()),reverse=True)[:5],ash)
print('P99 calls'); 
for n,r in rel.items(): print(n,min(b['calls'] for c in r['cells'].values() for b in c['blocks']),sum(max(p['ops'] for p in c['pooled'].values())<=100 for c in r['cells'].values()),len(r['cells']))
