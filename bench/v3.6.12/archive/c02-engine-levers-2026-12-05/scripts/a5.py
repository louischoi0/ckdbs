import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def fit(xs,ys):
    n=len(xs); mx=sum(xs)/n; my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs); sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys))
    a=sxy/sxx; b=my-a*mx
    ss_res=sum((y-(a*x+b))**2 for x,y in zip(xs,ys)); ss_tot=sum((y-my)**2 for y in ys)
    return a,b,1-ss_res/ss_tot,n
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/driver.json'))
    s=d['series']
    W=10
    xs=[];ys=[];cs=[]
    for j in range(0,600,W):
        q=s['delivery_queue_1s'][j:j+W]
        dl=sum(s['delivery_1s'][j:j+W]); oc=sum(s['oldest_calls_1s'][j:j+W]); ou=sum(s['oldest_us_1s'][j:j+W])
        if min(q)>=50 and dl>0 and oc>0:
            xs.append(ou/oc/1000.0); ys.append(W*1000.0/dl); cs.append(oc/dl)
    a,b,r2,n=fit(xs,ys)
    print(rep,'saturated bins',n,'fit cycle_ms = %.2f * w_ms + %.2f  r2=%.3f'%(a,b,r2),'calls/delivery mean %.2f'%(sum(cs)/len(cs)))
    # forced slope 10
    b10=sum(y-10*x for x,y in zip(xs,ys))/n
    print('   slope fixed 10 -> K=%.2f ms;'%b10, 'x range %.2f..%.2f, y range %.2f..%.2f'%(min(xs),max(xs),min(ys),max(ys)))
    # first saturated second
    q=s['delivery_queue_1s']
    first=next((i for i in range(600) if all(v>=50 for v in q[i:i+30])),None)
    print('   queue stays >=50 from second',first,'; w then (30s mean) %.3f ms'%(sum(s['oldest_us_1s'][first:first+30])/sum(s['oldest_calls_1s'][first:first+30])/1000) if first is not None else '')
    if first is not None:
        print('   delivery rate in the 30 s before/after: %.1f / %.1f per s'%(sum(s['delivery_1s'][max(0,first-30):first])/min(30,first) if first>0 else 0,sum(s['delivery_1s'][first:first+30])/30))
        tp=d['series']['tps_1s']
        print('   queued rate overall %.1f/s'%(d['inputs']['deliveries_queued']/600))
