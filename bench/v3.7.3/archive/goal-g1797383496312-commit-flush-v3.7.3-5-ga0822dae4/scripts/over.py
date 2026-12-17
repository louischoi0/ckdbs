# long log syncs against what else was in flight: body builds (1 MiB zero writes through their fsync), data syncs
import numpy as np,glob,sys
T=sys.argv[1]; s0,s1=float(sys.argv[2]),float(sys.argv[3])
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
A=[np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]; base=min(x['t0'][0] for x in A if len(x))
A=[x[((x['op']>1)|(x['len']>=1<<20))] for x in A]; a=np.concatenate(A); a=a[np.argsort(a['t0'])]; t=(a['t0']-base)/1e9; a=a[(t>=s0)&(t<s1)]
W=s1-s0; f=lambda x:(x-base)/1e9
b=a[(a['cls']==2)&(a['op']!=2)&((a['len']>=1<<20)|(a['op']==3))]; B=[];cur={}
for r in b:
  if r['op']==1:
    if r['off']==0: cur[r['tid']]=f(r['t0'])
  elif r['tid'] in cur: B.append((cur.pop(r['tid']),f(r['t1'])))
D=[(f(r['t0']),f(r['t1'])) for r in a[(a['cls']==1)&(a['op']>1)]]
l=a[(a['op']==2)&(a['cls']==2)]; L=np.array([(f(r['t0']),f(r['t1'])) for r in l])
def cover(I):
  g=np.zeros(int(W*1000)+1,bool)
  for x,y in I: g[int((x-s0)*1000):int((y-s0)*1000)+1]=True
  return g
gb,gd=cover(B),cover(D); print('bodies',len(B),'mean build s',np.mean([y-x for x,y in B]) if B else 0,'| wall share body %.3f data sync %.3f'%(gb.mean(),gd.mean()))
d=L[:,1]-L[:,0]
for lo,hi in ((0,.002),(.002,.008),(.008,.0165),(.0165,.05),(.05,99)):
  k=np.where((d>=lo)&(d<hi))[0]; 
  if not len(k): continue
  ob=sum(d[i] for i in k if gb[int((L[i,0]-s0)*1000):int((L[i,1]-s0)*1000)+1].any()); od=sum(d[i] for i in k if gd[int((L[i,0]-s0)*1000):int((L[i,1]-s0)*1000)+1].any()); S=d[k].sum()
  oo=sum(d[i] for i in k if gd[int((L[i,0]-s0)*1000):int((L[i,1]-s0)*1000)+1].any() and not gb[int((L[i,0]-s0)*1000):int((L[i,1]-s0)*1000)+1].any())
  print(f"{lo*1e3:.0f}-{hi*1e3:.0f} ms: {S/W*100:5.1f}% of wall; of that time beside a body build {ob/S*100:4.0f}%, beside a data sync {od/S*100:4.0f}% (data sync alone {oo/S*100:.0f}%)")
