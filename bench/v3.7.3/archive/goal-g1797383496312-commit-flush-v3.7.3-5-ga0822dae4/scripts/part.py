# wall time of the window partitioned by what the log writer is doing: gap, and syncs by length; data-sync overlap
import numpy as np,glob,sys
T=sys.argv[1]; s0,s1=float(sys.argv[2]),float(sys.argv[3])
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
parts=[]
for f in glob.glob(T+'/t.*'):
  a=np.fromfile(f,dt); parts.append(a[(a['op']==2)&(a['cls']==2)])
base=min(np.fromfile(f,dt,count=1)['t0'][0] for f in glob.glob(T+'/t.*') if np.fromfile(f,dt,count=1).size)
a=np.concatenate(parts); a=a[np.argsort(a['t0'])]; t=(a['t0']-base)/1e9; a=a[(t>=s0)&(t<s1)]; W=s1-s0
L=(a['t1']-a['t0'])/1e9; print('syncs/s',len(a)/W,'gap share %.3f'%(1-L.sum()/W))
for lo,hi in ((0,.0005),(.0005,.002),(.002,.008),(.008,.0165),(.0165,.05),(.05,99)):
  k=(L>=lo)&(L<hi); print(f"{lo*1e3:5.1f}-{hi*1e3:7.1f} ms: {k.sum()/W:7.1f}/s {L[k].sum()/W*100:5.1f}% of wall")
