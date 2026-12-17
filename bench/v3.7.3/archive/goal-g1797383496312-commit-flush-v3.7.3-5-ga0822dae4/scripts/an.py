import numpy as np, glob, sys, os
T=sys.argv[1]; skip=float(sys.argv[2]) if len(sys.argv)>2 else 70; end=float(sys.argv[3]) if len(sys.argv)>3 else 350
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
print('rec',dt.itemsize)
a=np.concatenate([np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]); a=a[np.argsort(a['t0'])]
base=a['t0'][0]; t=(a['t0']-base)/1e9
# window = from first big activity
m=(t>skip)&(t<end); w=a[m]; W=end-skip
d=(w['t1']-w['t0'])/1e3
names={1:'pwrite',2:'fdatasync',3:'fsync',4:'sfr'}; cl={1:'data',2:'log',3:'other'}
for c in (1,2,3):
  for o in (1,2,3,4):
    k=(w['op']==o)&(w['cls']==c)
    if k.sum(): x=d[k]; print(f"{cl[c]:5} {names[o]:9} n/s={k.sum()/W:8.1f} MB/s={w['len'][k].sum()/W/1e6:7.1f} mean={x.mean():8.0f}us p50={np.median(x):7.0f} p90={np.percentile(x,90):7.0f} p99={np.percentile(x,99):8.0f} max={x.max():9.0f} busy%={x.sum()/W/1e4:5.1f}")
ls=w[(w['op']==2)&(w['cls']==2)]; L=(ls['t1']-ls['t0'])/1e3
print('log syncs by thread',{int(x):int((ls['tid']==x).sum()) for x in np.unique(ls['tid'])})
edges=[0,256,512,1024,2048,4096,8192,16384,32768,65536,1e9]
for lo,hi in zip(edges,edges[1:]):
  k=(L>=lo)&(L<hi); print(f"  {lo:>7}-{hi:<8.0f} n={k.mean()*100:5.1f}% time={L[k].sum()/L.sum()*100:5.1f}%")
gap=(ls['t0'][1:].astype('i8')-ls['t1'][:-1].astype('i8'))/1e3
print('gap between log syncs p50/p90/mean',np.median(gap),np.percentile(gap,90),gap.mean())
ds=w[(w['op']>=2)&(w['cls']==1)]
def overlap(s0,s1,A): # overlap of each [s0,s1] with union-ish sorted intervals A
  r=np.zeros(len(s0))
  i=np.searchsorted(A['t1'],s0)
  for j in range(len(s0)):
    k=i[j]
    while k<len(A["t0"]) and A['t0'][k]<s1[j]:
      r[j]+=min(s1[j],A['t1'][k])-max(s0[j],A['t0'][k]); k+=1
  return r/1e3
ds=ds[np.argsort(ds['t1'])]
ov=overlap(ls['t0'].astype('i8'),ls['t1'].astype('i8'),{'t0':ds['t0'].astype('i8'),'t1':ds['t1'].astype('i8')})
k=ov>0; print(f"log syncs overlapping a data sync: {k.mean()*100:.1f}% of n, {L[k].sum()/L.sum()*100:.1f}% of time; mean {L[k].mean():.0f} vs {L[~k].mean():.0f}; overlapped time {ov.sum()/L.sum()*100:.1f}%")
big=w[(w['op']==1)&(w['cls']==2)&(w['len']>=262144)]; print('log body writes >=256K:',len(big), 'bytes MB/s', big['len'].sum()/W/1e6)
# device
D=np.array([l.split() for l in open(T+"/dev.txt").read().splitlines()[:-1]],dtype="f8"); td=(D[:,0]-base)/1e9; k=(td>skip)&(td<end); D=D[k]
dw=D[-1]-D[0]; s=dw[0]/1e9
print(f"device: w/s={dw[5-1]/s:.0f} MB/s={dw[6]*512/s/1e6:.1f} ms/w={dw[7]/max(dw[4],1):.2f} flush/s={dw[8]/s:.0f} ms/flush={dw[9]/max(dw[8],1):.2f} inflight w mean={D[:,2].mean():.1f} p50={np.median(D[:,2])} p90={np.percentile(D[:,2],90)} max={D[:,2].max()}")
# inflight during each log-sync class; flush completion time share
ts=D[:,0]; infl=D[:,2]
cs=np.concatenate([[0],np.cumsum(infl)])
i0=np.searchsorted(ts,ls['t0'].astype('f8')); i1=np.searchsorted(ts,ls['t1'].astype('f8'))
for lo,hi in zip(edges,edges[1:]):
  k=(L>=lo)&(L<hi)&(i1>i0)
  if k.sum():
    mi=((cs[i1[k]]-cs[i0[k]])/(i1[k]-i0[k])); sec=(D[np.minimum(i1[k],len(D)-1),6]-D[np.maximum(i0[k]-1,0),6])*512/1e3
    fl=(D[np.minimum(i1[k],len(D)-1),8]-D[np.maximum(i0[k]-1,0),8])
    print(f"  sync {lo}-{hi:.0f}: inflight at start {infl[np.maximum(i0[k]-1,0)].mean():6.1f} mean {mi.mean():6.1f}; device KB done {sec.mean():8.0f}; flushes {fl.mean():.1f}; rate MB/s {sec.sum()/1e3/(L[k].sum()/1e6):.1f}")
