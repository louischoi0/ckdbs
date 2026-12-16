# per-second lanes: what runs while log syncs are long; correlation with body builds, data syncs, checkpoint writes
import numpy as np, glob, sys
T=sys.argv[1]; s0=float(sys.argv[2]); s1=float(sys.argv[3])
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
a=np.concatenate([np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]); a=a[np.argsort(a['t0'])]; base=a['t0'][0]
D=np.array([l.split() for l in open(T+"/dev.txt").read().splitlines()[:-1]],dtype="f8")
t=(a['t0']-base)/1e9; td=(D[:,0]-base)/1e9
print(" sec | logsync n, mean us, >8ms ms | datasync n, busy ms | ckpt pages | body MB | log MB | dev w/s MB/s flush ms/w infl rd/s")
tot=[]
for s in np.arange(s0,s1):
  w=a[(t>=s)&(t<s+1)]; d=(w['t1']-w['t0'])/1e3
  l=(w['op']==2)&(w['cls']==2); L=d[l]; q=(w['op']>=2)&(w['cls']==1); p=(w['op']==1)&(w['cls']==1); b=(w['op']==1)&(w['cls']==2)&(w['len']>=262144); lo=(w['op']==1)&(w['cls']==2)&(w['len']<262144)
  k=np.where((td>=s)&(td<s+1))[0]; x=D[k[-1]]-D[k[0]]
  row=[s,l.sum(),L.mean() if len(L) else 0,L[L>8192].sum()/1e3,q.sum(),d[q].sum()/1e3,w['len'][p].sum()/8192,w['len'][b].sum()/1e6,w['len'][lo].sum()/1e6,x[4],x[6]*512/1e6,x[8],x[7]/max(x[4],1),D[k,2].mean(),x[3]]
  tot.append(row)
  if len(sys.argv)>4: print("%4d | %4d %7.0f %6.0f | %3d %6.0f | %6d | %4.0f | %5.1f | %6d %5.0f %4d %6.1f %5.0f %5d"%tuple(row))
M=np.array(tot); names="sec ln lmean lbig dn dbusy pages body logMB w MB fl msw infl rd".split()
for i,n in enumerate(names):
  print(f"{n:6} corr with lbig {np.corrcoef(M[:,i],M[:,3])[0,1]:.2f}", end='; ')
print()
for nm,k in (('body secs',M[:,7]>0),('no body, ckpt',(M[:,7]==0)&(M[:,6]>200)),('no body, no ckpt',(M[:,7]==0)&(M[:,6]<=200))):
  if k.sum(): print(nm,k.sum(),'lbig ms/s',M[k,3].mean(),'syncs/s',M[k,1].mean(),'w/s',M[k,9].mean(),'MB/s',M[k,10].mean(),'infl',M[k,13].mean())
