import json,re,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line):
    return dict(m.split('=',1) for m in line.split() if '=' in m)
rep=sys.argv[1]
d=json.load(open(base+rep+'/driver.json'))
w0=d['window']['start_unix_ns']/1e9
tps=d['series']['tps_1s']; n=len(tps)
cks=[];rolls=[];lo=-1e18;hi=1e18
for line in open(sp+rep+'.cklines',errors='replace'):
    u=int(line.split()[0])
    if 'checkpoint] run:' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        cks.append([s,e,int(k['pages']),k]); lo=max(lo,u-e-1); hi=min(hi,u-e)
    elif 'wal] roll' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        rolls.append([s,e,k]); lo=max(lo,u-e-1); hi=min(hi,u-e)
off=(lo+hi)/2
win=[c for c in cks if c[2]>0 and 0<=c[0]+off-w0 and c[1]+off-w0<n-5]
out=[]
for c in win[int(sys.argv[2]):int(sys.argv[3])]:
    s=c[0]+off-w0; e=c[1]+off-w0; i=int(s); k=c[3]
    nr=sum(1 for r in rolls if s<=r[0]+off-w0<s+5)
    print('t=%5.1f core %s dur %.2fs pages %5d %4.0f MB/s logpark %4dms datapark %4dms steps %s gate_parks %s | cycle tps %4d %s | rolls %d'%(s,k['core'],e-s,c[2],c[2]*8192/1e6/(e-s),int(k['log_park_us'])//1000,int(k['data_park_us'])//1000,k['steps'],k['gate_parks'],sum(tps[i:i+5])/5,'#'*int(sum(tps[i:i+5])/5/150),nr))
