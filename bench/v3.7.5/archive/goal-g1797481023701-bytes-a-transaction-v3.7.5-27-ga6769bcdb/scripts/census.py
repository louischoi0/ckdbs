#!/usr/bin/env python3
"""usage: census.py <census.txt> [t0 t1 tx] - deltas between the dumps nearest t0 and t1 (unix s), a transaction where tx is given."""
import sys
snaps=[];cur=None
for l in open(sys.argv[1]):
    f=l.split()
    if f[0]=='T': cur={'t':float(f[1]),'K':{},'C':{},'I':{}}; snaps.append(cur)
    elif f[0] in 'KC': cur[f[0]][int(f[1])]=[int(x) for x in f[2:]]
    else: cur['I'][(int(f[1]),int(f[2]),int(f[3]))]=[int(x) for x in f[4:]]
if len(sys.argv)>3:
    t0,t1=float(sys.argv[2]),float(sys.argv[3]); a=min(snaps,key=lambda s:abs(s['t']-t0)); b=min(snaps,key=lambda s:abs(s['t']-t1))
else: a,b=snaps[0],snaps[-1]
span=b['t']-a['t']; tx=float(sys.argv[4])*span/(t1-t0) if len(sys.argv)>4 else 0
D=lambda k,kk: [x-(a[k].get(kk,[0]*9)[i] if kk in a[k] else 0) for i,x in enumerate(b[k][kk])]
n=tx or 1
print(f'span {span:.1f} s tx {tx:.0f}'); tot=sum(D('K',k)[1] for k in b['K']); print('log bytes',tot, round(tot/n,1))
N={2:'COMMIT',3:'ABORT',4:'PAGE_INIT',5:'HEAP_INSERT',6:'OVERWRITE',7:'DELETE_MARK',8:'SLOT_RETIRE',10:'FPI',11:'CKPT_BEGIN',12:'CKPT_END',13:'PAD',14:'UNDO_WRITE',17:'INDEX_INSERT',35:'PACKED_PAGE_IMAGE'}
for k in sorted(b['K'],key=lambda k:-D('K',k)[1]): d=D('K',k); print(f"  kind {k:3d} {N.get(k,''):18s} n/tx {d[0]/n:9.4f} B/tx {d[1]/n:9.1f} {100*d[1]/tot:5.1f}%")
for c in b['C']: d=D('C',c); print('  copies cause',c,d, [round(x/n,4) for x in d])
it=sum(D('I',k)[1] for k in b['I'])
print('images B/tx',round(it/n,1),' (type,owner,cause 1=fault 2=ckpt 3=drain): n/tx B/tx share  in2(bytes share) in1 wiped(bytes share)')
for k in sorted(b['I'],key=lambda k:-D('I',k)[1]):
    d=D('I',k)
    if d[1]<it/500: continue
    print(f"  {str(k):22s} {d[0]/n:8.4f} {d[1]/n:8.1f} {100*d[1]/it:5.1f}%  in2 {d[2]/max(d[0],1):5.2f} in1 {d[4]/max(d[0],1):5.2f} wiped {d[5]/max(d[0],1):5.2f}")
s=[sum(D('I',k)[i] for k in b['I']) for i in range(7)]
print('all: n',s[0],'bytes',s[1],'in2 bytes share',round(s[3]/s[1],3),'in1 n share',round(s[4]/s[0],3),'wiped bytes share',round(s[6]/s[1],3))
