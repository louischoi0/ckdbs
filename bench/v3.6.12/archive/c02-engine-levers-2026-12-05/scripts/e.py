import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def sim(arr, K, c, p, leaves0, scale=1.0, dt=0.001):
    # arr: arrivals per second list (600). FIFO fluid w/ discrete jobs.
    # returns completed/queued, p90 (s)
    import collections
    q=collections.deque(); delivered=0.0; lat=[]; t=0.0; queued=0
    work=0.0  # progress of current job
    acc=0.0
    steps=int(600/dt)
    for i in range(steps):
        sec=int(i*dt)
        acc+=arr[sec]*scale*dt
        while acc>=1.0:
            acc-=1.0; q.append(i*dt); queued+=1
        if q:
            leaves=leaves0+delivered*10/10/167.7   # per-district emptied leaves: delivered orders per district /167.7; each delivery delivers 1 order per district
            w=c+p*leaves
            hold=(10*w+K)/1000.0
            work+=dt/hold
            while work>=1.0 and q:
                work-=1.0; a=q.popleft(); lat.append(i*dt-a); delivered+=1
            if not q: work=0.0
    lat.sort()
    p90=lat[int(0.9*len(lat))-1] if lat else 0
    return len(lat)/queued, p90, delivered
for rep,K in [('rep1',3.44),('rep2',3.57),('rep3',4.34)]:
    d=json.load(open(R+rep+'/driver.json')); s=d['series']
    dl=s['delivery_1s']; q=s['delivery_queue_1s']
    arr=[dl[0]+q[0]]+[max(0,dl[i]+q[i]-q[i-1]) for i in range(1,600)]
    c0=json.load(open(R+rep+'/collect.json'))
    rs={r[1]:r for r in c0['engine_start']['relation_stats']}
    del0=rs['oc_new_order'][2]
    leaves0=del0/10/167.7
    ou=s['oldest_us_1s']; oc=s['oldest_calls_1s']
    w0=sum(ou[:10])/sum(oc[:10])/1000; w1=sum(ou[-30:])/sum(oc[-30:])/1000
    re={r[1]:r for r in c0['engine_end']['relation_stats']}
    leaves1=re['oc_new_order'][2]/10/167.7
    p=(w1-w0)/(leaves1-leaves0); c=w0-p*leaves0
    print('==',rep,'arr sum',sum(arr),'leaves0 %.0f leaves1 %.0f p=%.2f us c=%.3f ms K=%.2f'%(leaves0,leaves1,p*1000,c,K))
    for label,pp,cc in [('today',p,c),('DLV3 -36%',p*0.64,c),('DLV3 -52%',p*0.48,c),('DLV3 -20%',p*0.8,c),('bypass 0.05us',0.00005,c),('bypass 0.10us',0.0001,c+0.02)]:
        for scale in (1.0,1.4):
            for dK in (0,1.0,2.0):
                r,p90,dv=sim(arr,K+dK,cc,pp,leaves0,scale)
                print('  %-14s x%.1f K+%.0f: ratio %.3f p90 %.1f s deliv %d'%(label,scale,dK,r,p90,dv))
