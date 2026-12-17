# stall seconds, and the device bytes, flushes, requests between stalls, from the trace
import numpy as np,glob,sys
T=sys.argv[1]
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
a=np.concatenate([np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]); a=a[np.argsort(a['t0'])]; base=a['t0'][0]
D=np.array([l.split() for l in open(T+"/dev.txt").read().splitlines()[:-1]],dtype="f8"); td=(D[:,0]-base)/1e9
w=a[(a['op']==2)&(a['cls']==2)]; t=(w['t1']-base)/1e9; L=(w['t1']-w['t0'])/1e3
bw=a[(a['op']==1)&(a['cls']==2)&(a['len']>=262144)]; tb=(bw['t0']-base)/1e9
S=[]
for s in range(5,int(t.max())):
  k=(t>=s)&(t<s+1); S.append((s, (L[k].mean() if k.sum() else 1e6)>8000))
runs=[];cur=None
for s,b in S:
  if cur is None or cur[2]!=b: cur=[s,s+1,b]; runs.append(cur)
  else: cur[1]=s+1
for r in runs:
  i=np.searchsorted(td,[r[0],min(r[1],td[-1]-.01)]); x=D[i[1]]-D[i[0]]
  print(f"{'STALL' if r[2] else 'fast '} {r[0]:4d}-{r[1]:4d} {r[1]-r[0]:3d}s dev {x[6]*512/1e9:5.2f} GB ({x[6]*512/1e6/(r[1]-r[0]):4.0f} MB/s) writes {x[4]:7.0f} flushes {x[8]:6.0f} reads MB {x[3]:5.0f} body files {((tb>=r[0])&(tb<r[1])).sum()/64:.1f}")
n=sum(r[1]-r[0] for r in runs if r[2]); print('stall share',n/sum(r[1]-r[0] for r in runs))
