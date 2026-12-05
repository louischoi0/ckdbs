import json
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def fit(xs,ys):
    n=len(xs); mx=sum(xs)/n; my=sum(ys)/n
    sxx=sum((x-mx)**2 for x in xs); sxy=sum((x-mx)*(y-my) for x,y in zip(xs,ys)); syy=sum((y-my)**2 for y in ys)
    b=sxy/sxx; a=my-b*mx; return b,a,sxy*sxy/(sxx*syy)
def fit2(x1,x2,y):
    # y = a + b1 x1 + b2 x2 via normal equations
    n=len(y); m1=sum(x1)/n; m2=sum(x2)/n; my=sum(y)/n
    s11=sum((a-m1)**2 for a in x1); s22=sum((a-m2)**2 for a in x2); s12=sum((a-m1)*(b-m2) for a,b in zip(x1,x2))
    s1y=sum((a-m1)*(c-my) for a,c in zip(x1,y)); s2y=sum((a-m2)*(c-my) for a,c in zip(x2,y))
    det=s11*s22-s12*s12
    b1=(s1y*s22-s2y*s12)/det; b2=(s2y*s11-s1y*s12)/det
    a=my-b1*m1-b2*m2
    sse=sum((c-(a+b1*p+b2*q))**2 for p,q,c in zip(x1,x2,y)); sst=sum((c-my)**2 for c in y)
    return b1,b2,a,1-sse/sst
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(R+rep+'/driver.json')); s=d['series']
    dl=s['delivery_1s']; q=s['delivery_queue_1s']; oc=s['oldest_calls_1s']; ou=s['oldest_us_1s']; tps=s['tps_1s']
    for B in (10,30):
        W=[];T=[];Y=[]
        for i in range(0,600,B):
            D=sum(dl[i:i+B]); 
            if min(q[i:i+B])<50 or D==0: continue
            W.append(sum(ou[i:i+B])/sum(oc[i:i+B])/1000); T.append((sum(tps[i:i+B])-D)/B/1000); Y.append(B*1000/D)
        b1,b2,a,r2=fit2(W,T,Y)
        print(rep,'bin',B,'n',len(Y),'ms/deliv = %.2f*w + %.2f*(term ktps) + %.2f  r2 %.3f ; mean ktps %.2f'%(b1,b2,a,r2,sum(T)/len(T)))
        Kb=[y-10*w for y,w in zip(Y,W)]
        b,a,r2=fit(T,Kb); print('     K(slope10) vs ktps: %.2f ms per 1000 tps + %.2f, r2 %.3f'%(b,a,r2))
        b,a,r2=fit(T,W); print('     w vs ktps: %.3f ms per 1000 tps, r2 %.3f'%(b,r2))
