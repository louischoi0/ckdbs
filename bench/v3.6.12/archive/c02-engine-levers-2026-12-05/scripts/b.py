import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def fit(xs,ys):
    n=len(xs); mx=sum(xs)/n; my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs); sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys)); syy=sum((y-my)**2 for y in ys)
    b=sxy/sxx; a=my-b*mx; r2=sxy*sxy/(sxx*syy)
    return b,a,r2
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(R+rep+'/driver.json'))
    s=d['series']; inp=d['inputs']
    dl=s['delivery_1s']; q=s['delivery_queue_1s']; oc=s['oldest_calls_1s']; ou=s['oldest_us_1s']; tps=s['tps_1s']
    print('==',rep,'nopm',d['throughput']['nopm'],'deliv',inp['deliveries_run'],'queued',inp['deliveries_queued'],
          'ratio %.3f'%(inp['deliveries_run']/inp['deliveries_queued']),'p90',d['tx']['delivery']['p90_ms'],
          'lost',inp['delivery_lost_race'],'skipped',inp['districts_skipped'],'exh',inp['delivery_race_exhausted'])
    print(' sum delivery_1s',sum(dl),'sum tps',sum(tps),'oldest calls',sum(oc),'oldest us mean',sum(ou)/sum(oc))
    xs=[];ys=[]
    for i in range(0,600,10):
        D=sum(dl[i:i+10]); C=sum(oc[i:i+10]); U=sum(ou[i:i+10]); Q=min(q[i:i+10])
        w=U/C/1000 if C else 0
        if i%60==0: print('  t=%3d deliv/s %.1f w=%.3f ms calls/deliv %.2f queue %d tps %.0f'%(i,D/10,w,C/D if D else 0,q[i+9],sum(tps[i:i+10])/10))
        if Q>=50 and D>0:
            xs.append(w); ys.append(10000/D)
    b,a,r2=fit(xs,ys)
    print(' fit: ms/deliv = %.2f*w + %.2f r2 %.3f n=%d'%(b,a,r2,len(xs)))
    K=sum(y-10*x for x,y in zip(xs,ys))/len(xs)
    print(' K at slope 10: %.2f'%K)
    # alt slopes: calls per delivery
    # first second queue exceeds 50
    first=[i for i in range(600) if q[i]>=50]
    print(' first sec queue>=50',first[0] if first else None, 'final queue',q[-1], 'max q',max(q))
    # queued rate: tps*0.04? approx queued/600
    print(' queued/s %.1f completed/s %.1f'%(inp['deliveries_queued']/600, inp['deliveries_run']/600))
    print(' w first10 %.3f last10 %.3f'%(sum(ou[:10])/sum(oc[:10])/1000,sum(ou[-10:])/sum(oc[-10:])/1000))
