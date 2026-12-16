# log sync latency by whether a data sync was in flight at its START, inside the same second; data sync lengths
import numpy as np,glob,sys
T=sys.argv[1]; s0,s1=float(sys.argv[2]),float(sys.argv[3])
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
A=[np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]; base=min(x['t0'][0] for x in A if len(x))
a=np.concatenate([x[x['op']>1] for x in A]); a=a[np.argsort(a['t0'])]; t=(a['t0']-base)/1e9; a=a[(t>=s0)&(t<s1)]
W=s1-s0
D=a[a['cls']==1]; D=D[np.argsort(D['t0'])]; l=a[(a['cls']==2)&(a['op']==2)]
dl=(D['t1']-D['t0'])/1e6; print('data syncs/s %.1f'%(len(D)/W)); 
for lo,hi in ((0,1),(1,4),(4,16),(16,64),(64,256),(256,1e6)):
  k=(dl>=lo)&(dl<hi); print(f"  data sync {lo}-{hi:.0f} ms: {k.sum()/W:5.1f}/s {dl[k].sum()/W/10:5.1f}% of wall")
i=np.searchsorted(D['t0'],l['t0'],side='right')-1; m=np.maximum.accumulate(D['t1']); inf=(i>=0)&(m[np.maximum(i,0)]>l['t0'])
d=(l['t1']-l['t0'])/1e6; s=((l['t0']-base)/1e9).astype(int); r=[];n0=[];n1=[]
for q in np.unique(s):
  k=s==q; x,y=d[k&inf],d[k&~inf]
  if len(x)>=1 and len(y)>=1: r.append((x.mean(),y.mean(),len(x),len(y),q))
r=np.array(r); g=lambda v:np.median(v)
print('started beside a data sync: %.1f%% of syncs, %.1f%% of sync time; mean %.2f ms against %.2f'%(inf.mean()*100,d[inf].sum()/d.sum()*100,d[inf].mean(),d[~inf].mean()))
for nm,lo,hi in (('fast seconds',0,1),('middle',1,5),('slow seconds',5,1e9)):
  k=(r[:,1]>=lo)&(r[:,1]<hi); 
  if k.sum(): print(nm,k.sum(),'s: beside %.2f ms, alone %.2f ms (means of seconds)'%(r[k,0].mean(),r[k,1].mean()))
