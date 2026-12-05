import sys,statistics as st
from ev1 import load
rep=sys.argv[1]; a0=int(sys.argv[2]); a1=int(sys.argv[3])
d,w0,tps,rolls,cks,off,b=load(rep)
n=len(tps)
ck={}
for t,kv in cks:
    a=kv['start_ns']/1e9+off-w0
    if 0<=a<n: ck[int(a)]=(a,kv)
rc=[0]*n; gate=[0]*n; hdr=[0]*n; dirs=[0]*n
for t,kv in rolls:
    a=kv['start_ns']/1e9+off-w0
    if 0<=a<n: rc[int(a)]+=1; gate[int(a)]+=kv['sync_gate_us']; hdr[int(a)]=max(hdr[int(a)],kv['header_us']); dirs[int(a)]=max(dirs[int(a)],kv['dirsync_us'])
for s in range(a0,a1):
    c=ck.get(s)
    print('%3d %5d %-30s rolls %d gate_ms %5.1f hdr_ms %5.1f dirsync_ms %5.1f %s'%(s,tps[s],'#'*(tps[s]//200),rc[s],gate[s]/1e3,hdr[s]/1e3,dirs[s]/1e3,('CK c%d @%.2f wall %4d ms pages %5d logpark %4d datapark %3d parks %d'%(c[1]['core'],c[0]-s,c[1]['wall_us']//1000,c[1]['pages'],c[1]['log_park_us']//1000,c[1]['data_park_us']//1000,c[1]['gate_parks'])) if c else ''))
