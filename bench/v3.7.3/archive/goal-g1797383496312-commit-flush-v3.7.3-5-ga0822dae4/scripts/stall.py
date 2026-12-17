import numpy as np,glob,sys
T=sys.argv[1]; s0,s1,st=map(float,sys.argv[2:5])
dt=np.dtype([('t0','u8'),('t1','u8'),('off','u8'),('len','u4'),('op','u1'),('cls','u1'),('fd','u2'),('tid','u4'),('ino','u4')])
a=np.concatenate([np.fromfile(f,dt) for f in glob.glob(T+'/t.*')]); a=a[np.argsort(a['t0'])]; base=a['t0'][0]
D=np.array([l.split() for l in open(T+"/dev.txt").read().splitlines()[:-1]],dtype="f8"); td=(D[:,0]-base)/1e9; t=(a['t0']-base)/1e9
for s in np.arange(s0,s1,st):
  k=np.where((td>=s)&(td<s+st))[0]; x=D[k[-1]]-D[k[0]]; w=a[(t>=s)&(t<s+st)]
  q=w[w['op']>1]; ev=' '.join(f"{'DL?'[c-1]}{'.Wdfs'[o]}{(b-aa)/1e6:.1f}" for o,c,aa,b in zip(q['op'],q['cls'],q['t0'].astype('f8'),q['t1'].astype('f8')))
  p=w[w['op']==1]
  print(f"{s:7.2f} w {x[4]:5.0f} KB {x[6]/2:7.0f} ms/w {x[7]/max(x[4],1):6.2f} fl {x[8]:3.0f} ms/fl {x[9]/max(x[8],1):6.2f} rd {x[3]:3.0f} infl {D[k,2].min():.0f}-{D[k,2].max():.0f} pwD {p['len'][p['cls']==1].sum()/1024:.0f}K pwL {p['len'][p['cls']==2].sum()/1024:.0f}K | {ev[:150]}")
