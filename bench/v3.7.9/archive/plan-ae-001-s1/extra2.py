import json,sys,os
sys.path.insert(0,'tools')
import plan_ae_001_s1_report as R
D=os.path.expanduser('~/bench-runs/plan-ae-001/s1/')
rel=json.load(open(D+'s1.json'))['relations'];rel.update(json.load(open(D+'topup.json'))['relations'])
bad=[];nb=0
for n,r in rel.items():
    for part in('cells','sat'):
        for k,c in r[part].items():
            v=R.verdict(c)
            if v=='-':continue
            nb+=1;w,l=(v,'scan' if v=='index' else 'index')
            if c['pooled'][w]['p99']>=c['pooled'][l]['p99'] or min(x/y for x,y in zip(R.by_round(c,w,'qps'),R.by_round(c,l,'qps')))<=1: bad.append((n,part,k,v,c['pooled'][w],c['pooled'][l]))
print(nb,'verdicts; disagree',bad)
coef={a:R.fit(rel['n100k']['cells'],100000,a) for a in('index','scan')}
for n,r in rel.items():
    w=[];lw=0;ln=0
    for k,c in r['cells'].items():
        s={a:sum(x*y for x,y in zip(coef[a],R.counts(c,r['rows'],a))) for a in coef}
        wrong=(s['index']<s['scan'])!=(c['pooled']['index']['p50']<c['pooled']['scan']['p50'])
        if c['limit']: ln+=1;lw+=wrong
        share=c['matched']/r['rows']<.05
        if not c['limit'] and share!=(c['pooled']['index']['p50']<c['pooled']['scan']['p50']): w.append(k)
    print(n,'LIMIT cells',ln,'price wrong',lw,'| 5% share wrong, no LIMIT',w)
fl=[x for r in rel.values() for c in r['cells'].values() if c['pooled']['index']['p50']>=100 for x in R.ratios(c,'none','index')]
fs=[x for r in rel.values() for c in r['cells'].values() if c['pooled']['index']['p50']<100 for x in R.ratios(c,'none','index')]
print(len(fl),sum(abs(x-1)>.15 for x in fl),min(fl),max(fl),'|',len(fs),min(fs),max(fs))
print('dev bytes',{b.get('read_bytes') for r in rel.values() for p in('cells','sat') for c in r[p].values() for b in c['blocks']})
import statistics as S
print('client max top', max(b['client_us']/(b['wall_s']/b['calls']*1e6) for n,r in rel.items() if 'top' in n for c in r['cells'].values() for b in c['blocks']))
