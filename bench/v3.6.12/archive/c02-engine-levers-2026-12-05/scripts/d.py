import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(R+rep+'/driver.json'))
    s=d['series']
    dl=s['delivery_1s']; q=s['delivery_queue_1s']; oc=s['oldest_calls_1s']; ou=s['oldest_us_1s']; tps=s['tps_1s']
    print('==',rep)
    for i in range(0,600,60):
        D=sum(dl[i:i+60]); T=sum(tps[i:i+60])
        print('  min %d term tps %.0f deliv/s %.1f w %.3f walk-s/s %.3f qend %d'%(i//60,(T-D)/60,D/60,sum(ou[i:i+60])/sum(oc[i:i+60])/1000, sum(ou[i:i+60])/60e6, q[i+59]))
    # correlation in 10s bins between terminal tps and w
    xs=[];ys=[]
    for i in range(0,600,10):
        xs.append((sum(tps[i:i+10])-sum(dl[i:i+10]))/10); ys.append(sum(ou[i:i+10])/sum(oc[i:i+10]))
    n=len(xs);mx=sum(xs)/n;my=sum(ys)/n
    r=sum((x-mx)*(y-my) for x,y in zip(xs,ys))/ (sum((x-mx)**2 for x in xs)*sum((y-my)**2 for y in ys))**.5
    print(' corr(term tps, w) 10s bins %.3f'%r)
    print(' 10s term tps:',[int((sum(tps[i:i+10])-sum(dl[i:i+10]))/10) for i in range(0,600,10)])
