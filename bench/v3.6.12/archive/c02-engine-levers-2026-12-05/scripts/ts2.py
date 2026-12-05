import json,re,sys,statistics as st
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
sp='/tmp/claude-1000/s/400469866438/scratchpad/'
def kv(line):
    return dict(m.split('=',1) for m in line.split() if '=' in m)
rep=sys.argv[1]; a=int(sys.argv[2]); b=int(sys.argv[3])
d=json.load(open(base+rep+'/driver.json'))
w0=d['window']['start_unix_ns']/1e9
tps=d['series']['tps_1s']
cks=[];rolls=[];lo=-1e18;hi=1e18
for line in open(sp+rep+'.cklines',errors='replace'):
    u=int(line.split()[0])
    if 'checkpoint] run:' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        cks.append((s,e,int(k['pages']),int(k['core']),int(k['log_park_us']),int(k['data_park_us'])))
        lo=max(lo,u-e-1); hi=min(hi,u-e)
    elif 'wal] roll' in line:
        k=kv(line); s=int(k['start_ns'])/1e9; e=int(k['end_ns'])/1e9
        rolls.append((s,e,int(k['hold_us']),int(k['sync_gate_us'])))
        lo=max(lo,u-e-1); hi=min(hi,u-e)
off=(lo+hi)/2
n=len(tps)
for i in range(a,b):
    ck=[(round(s+off-w0-i,2),round(e+off-w0-i,2),p) for (s,e,p,c,lp,dp) in cks if p>0 and s+off-w0<i+1 and e+off-w0>i]
    rl=[(round(s+off-w0-i,2),h//1000) for (s,e,h,g) in rolls if i<=s+off-w0<i+1]
    print(i,tps[i],'#'*(tps[i]//150),'CK' if ck else '',ck if ck else '','ROLL(at,hold_ms)' if rl else '',rl if rl else '')
