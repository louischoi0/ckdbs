import json,statistics as S
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
def lsq(xs,ys):
    n=len(xs);mx=sum(xs)/n;my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs);sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys))
    b=sxy/sxx;a=my-b*mx
    sst=sum((y-my)**2 for y in ys);sse=sum((y-a-b*x)**2 for x,y in zip(xs,ys))
    return a,b,1-sse/sst
def sim(arr,q0,c0,p,L0,K,f=1.0,hop=None,scale=1.0,Kadd=0.0,collide=0.0):
    # arr: arrivals per second; fluid FIFO; capacity 1000/(10w+K) per s
    q=q0*1.0; done=0.0; A=[];D=[]; cumA=q0; cumD=0.0
    for t in range(len(arr)):
        a=arr[t]*scale; cumA+=a
        leaves=L0+done/167.7   # emptied leaves a district
        if hop is None: w=c0+p*f*leaves
        else: w=c0+leaves*((1-collide)*hop+collide*p)
        cap=1000.0/(10*w/1000.0+K+Kadd)   # w in us
        d=min(cap,cumA-cumD)
        cumD+=d; done+=d
        A.append(cumA);D.append(cumD)
    # response time per unit of arrival: time when cumD reaches that arrival's index
    import bisect
    resp=[]
    for t in range(len(arr)):
        a_idx=A[t]
        j=bisect.bisect_left(D,a_idx)
        if j<len(D): resp.append(max(0,j-t))
        # weight by arrivals
    # completed within window: those with j<len
    comp=D[-1]; queued=A[-1]-q0
    # p90 over completed deliveries (driver measures completed ones)
    rs=[];ws=[]
    for t in range(len(arr)):
        j=bisect.bisect_left(D,A[t])
        if j<len(D): rs.append(max(0,j-t)); ws.append(arr[t]*scale)
    tot=sum(ws); acc=0; p90=None
    for r_,w_ in sorted(zip(rs,ws)):
        acc+=w_
        if acc>=0.9*tot: p90=r_;break
    return comp/ (queued+q0) if (queued+q0) else 0, comp/queued, p90, comp/len(arr)
for r in reps:
    d=json.load(open(R+r+'/driver.json'))
    s=d['series']; dl=s['delivery_1s']; q=s['delivery_queue_1s']; oc=s['oldest_calls_1s']; ou=s['oldest_us_1s']
    arr=[dl[0]+q[0]]+[dl[t]+q[t]-q[t-1] for t in range(1,600)]
    arr=[max(0,a) for a in arr]
    # w per 10s bin vs cumulative deliveries
    xs=[];ys=[];cyc=[];wb=[]
    cum=0
    for b in range(60):
        sl=slice(b*10,b*10+10)
        calls=sum(oc[sl]); us=sum(ou[sl]); n=sum(dl[sl])
        if calls==0: cum+=n; continue
        w=us/calls
        xs.append((cum+n/2)/167.7); ys.append(w)
        if min(q[sl])>=50 and n>0:
            cyc.append(10000.0/n); wb.append(w/1000.0)
        cum+=n
    a,b_,r2=lsq(xs,ys)
    Ks=[c-10*w for c,w in zip(cyc,wb)]
    K=S.mean(Ks) if Ks else float('nan')
    fa,fb,fr2=lsq(wb,cyc) if len(wb)>3 else (0,0,0)
    w10=sum(ou[:10])/sum(oc[:10]); wl=sum(ou[-60:])/sum(oc[-60:])
    print('==',r,'arrivals/s %.1f completed/s %.1f q0 %d qend %d'%(sum(arr)/600,sum(dl)/600,q[0],q[-1]))
    print('  w = %.1f us + %.3f us x emptied-leaves-a-district-in-window (r2 %.3f); w first10s %.0f last60s %.0f us'%(a,b_,r2,w10,wl))
    print('  saturated bins %d: ms/Delivery = %.2f*w + %.2f (r2 %.3f); K at slope 10 = %.2f ms'%(len(wb),fb,fa,fr2,K))
    tx=d['tx']['delivery']
    print('  measured completed/queued %.3f p90 %.1f s'%(tx['commits']/d['inputs']['deliveries_queued'],tx['p90_ms']/1e3))
    # model: c0=a (includes pre-window leaves), p=b_
    base=dict(arr=arr,q0=q[0]-arr[0] if q[0]>arr[0] else 0,c0=a,p=b_,L0=0,K=K)
    print('  model today', [round(x,3) if x is not None else None for x in sim(**base)])
    for sc in (1.0,1.05,1.1,1.2,1.3,1.4,1.5):
        row=[]
        for name,kw in (('asis',{}),('DLV3 f.64',dict(f=0.64)),('DLV3 f.80',dict(f=0.80)),('DLV1 hop.1us',dict(hop=0.10)),('DLV1 hop.1 +9%collide',dict(hop=0.10,collide=0.09)),('DLV1 hop.1 K+1',dict(hop=0.10,Kadd=1.0)),('DLV1 hop.1 K+2',dict(hop=0.10,Kadd=2.0))):
            # scale also grows leaves faster (done grows with completions)
            res=sim(scale=sc,**base,**kw)
            row.append('%s %.3f/%ss/%.0f'%(name,res[1],res[2],res[3]))
        print('   x%.2f '%sc+' | '.join(row))
