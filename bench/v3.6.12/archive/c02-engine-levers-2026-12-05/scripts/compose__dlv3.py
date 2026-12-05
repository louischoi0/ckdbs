import json,statistics as S,bisect
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
def lsq(xs,ys):
    n=len(xs);mx=sum(xs)/n;my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs);sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys))
    b=sxy/sxx;return my-b*mx,b
def sim(arr,q0,fix,p,L0,K,scale=1.0,Kadd=0.0):
    cumA=q0;cumD=0.0;A=[];D=[]
    for t in range(len(arr)):
        cumA+=arr[t]*scale
        w=fix+p*(L0+cumD/167.7)          # us; leaves a district emptied so far
        cap=1000.0/(10*w/1000.0+K+Kadd)
        cumD+=min(cap,cumA-cumD); A.append(cumA);D.append(cumD)
    rs=[];ws=[]
    for t in range(len(arr)):
        j=bisect.bisect_left(D,A[t])
        if j<len(D): rs.append(max(0,j-t)); ws.append(arr[t]*scale)
    tot=sum(ws);acc=0;p90=None
    for r_,w_ in sorted(zip(rs,ws)):
        acc+=w_
        if acc>=0.9*tot: p90=r_;break
    return D[-1]/(A[-1]-q0), p90, D[-1]/len(arr), 1000.0/(10*(fix+p*(L0+cumD/167.7))/1000.0+K+Kadd)
for r in reps:
    d=json.load(open(R+r+'/driver.json')); c=json.load(open(R+r+'/collect.json'))
    Ls=[x for x in c['engine_start']['relation_stats'] if x[1]=='oc_new_order'][0][8]
    Le=[x for x in c['engine_end']['relation_stats'] if x[1]=='oc_new_order'][0][8]
    s=d['series']; dl=s['delivery_1s']; q=s['delivery_queue_1s']; oc=s['oldest_calls_1s']; ou=s['oldest_us_1s']
    arr=[max(0,dl[0]+q[0])]+[max(0,dl[t]+q[t]-q[t-1]) for t in range(1,600)]
    L0=Ls/10.0
    xs=[];ys=[];Ks=[];cum=0
    for b in range(60):
        sl=slice(b*10,b*10+10); calls=sum(oc[sl]); us=sum(ou[sl]); n=sum(dl[sl])
        if calls:
            w=us/calls; xs.append(L0+(cum+n/2)/167.7); ys.append(w)
            if min(q[sl])>=50 and n>0: Ks.append(10000.0/n-10*w/1000.0)
        cum+=n
    fix,p=lsq(xs,ys); K=S.mean(Ks)
    print('==',r,'leaves %d->%d  w = %.0f us + %.2f us x emptied leaves a district; K %.2f ms; arrivals %.1f/s'%(Ls,Le,fix,p,K,sum(arr)/600))
    base=dict(arr=arr,q0=0,fix=fix,p=p,L0=L0,K=K)
    variants=[('as-is',{}),('DLV3 -36%/leaf',dict(p=p*0.64)),('DLV3 -20%/leaf',dict(p=p*0.80)),
              ('DLV1 hop 0.10us fix 60us',dict(fix=60,p=0.10)),('DLV1 +9% collide',dict(fix=60,p=0.10*0.91+p*0.09)),
              ('DLV1 K+1ms',dict(fix=60,p=0.10,Kadd=1.0)),('DLV1 K+2ms',dict(fix=60,p=0.10,Kadd=2.0))]
    for name,kw in variants:
        row=[]
        for sc in (1.13,1.2,1.4,1.45,1.5,1.6,1.7,1.8):
            kk=dict(base); kk.update(kw)
            cq,p90,rate,capend=sim(scale=sc,**kk)
            row.append('x%.2f %.3f/%ss'%(sc,cq,p90))
        print('  %-26s'%name,' | '.join(row), ' cap_end(x1.5) %.0f/s'%capend)
