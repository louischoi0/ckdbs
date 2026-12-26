# per-second attribution: device flush mean against where the checkpoint run stands
import numpy as np,sys,os,re,glob,datetime
R='/home/ukjin/bench-runs/g1798104032323'
cells={l.split()[0]:l.split()[3] for l in open(R+'/cells.txt')}
for c in sys.argv[1:]:
    p=f'{R}/dev/{c}.txt'
    L=[l for l in open(p) if l.count(" ")==9]; D=np.array([l.split() for l in L[:-1]],dtype=float)
    off=os.path.getmtime(p)-D[-1,0]/1e9; w=D[:,0]/1e9+off
    s0=int(w[0])+1; n=int(w[-1])-s0; idx=np.searchsorted(w,s0+np.arange(n+1)); d=np.diff(D[idx],axis=0)
    act=np.where(d[:,8]>50)[0]; e=act[-1]; lo=max(0,e-(298 if c[1]=="S" else 598)); d=d[lo:e-1]; t0=s0+lo; m=len(d)
    st=(d[:,9]/np.maximum(d[:,8],1))>=4
    ck=np.zeros(m,bool); ends=[]
    for l in open(glob.glob(cells[c]+'/*/rep1/engine.log')[0],errors='replace'):
        if 'PGS' in l: pass
        a=re.match(r'(\d+) INFO \[checkpoint\] anchor published',l)
        if a: ends.append(int(a[1])-t0); continue
        a=re.match(r'(\d+) INFO \[checkpoint\] run: .*wall_us=(\d+)',l)
        if a: x=int(a[1])-t0; ck[max(0,int(x-int(a[2])/1e6)):max(0,x+1)]=True; continue
        a=re.match(r'(\S+ \S+) UTC .*checkpoint complete.*write=([\d.]+) s, sync=([\d.]+) s',l)
        if a:
            x=datetime.datetime.fromisoformat(a[1]).replace(tzinfo=datetime.timezone.utc).timestamp()-t0
            ends.append(x); ck[max(0,int(x-float(a[2])-float(a[3]))):max(0,int(x)+1)]=True
    E=np.array([x for x in ends if 0<=x<m])
    near=np.zeros(m,bool)
    for x in E: near[max(0,int(x)-1):int(x)+2]=True
    r=lambda k:f'{(st&k).sum()}/{k.sum()} = {100*(st&k).sum()/max(k.sum(),1):.1f}%'
    print(c,'stalled',st.sum(),'of',m,'| runs ended',len(E),'| within 1 s of a run end',r(near),'| else',r(~near), '| inside a run',r(ck),'| between runs',r(~ck))
    q=d[:,6]/2048; o=np.argsort(q); print('   by MB/s quartile (low to high):',[f'{q[k].mean():.0f}:{st[k].sum()}' for k in np.array_split(o,4)])
    if st.sum()<5: continue
    # what the second before a stall's first second looked like
    f=[i for i in range(1,m) if st[i] and not st[i-1]]; b=[i-1 for i in f]; a=[i for i in range(m) if not st[i] and not (i+1<m and st[i+1])]
    print('   stalls begin',len(f),'| write MB/s, writes/s, flushes/s the second before',*(int(v) for v in (q[b].mean(),d[b,4].mean(),d[b,8].mean())),'| other quiet seconds',*(int(v) for v in (q[a].mean(),d[a,4].mean(),d[a,8].mean())))
